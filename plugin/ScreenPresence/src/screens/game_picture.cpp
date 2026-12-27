// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See game_picture.h. The compressed formats keep blocks of 4 x 4 points: two colours, and for each point which of four
// colours it has, the two or one of two mixed from them. DXT5 has the same behind 8 bytes for the transparency, which
// isn't needed here.
#include "game_picture.h"

#include "../video/pixels.h"

#include <algorithm>
#include <cstdint>

namespace
{
	constexpr UINT kBlockSize = 4;  // points in width and in height
	constexpr size_t kColourBytes = 8;
	constexpr size_t kTransparencyBytes = 8;
	constexpr int kColours = 3;     // blue, green, red
	constexpr uint32_t kOpaque = 0xFF;

	struct Picture
	{
		PixelBuffer pixels;
		UINT width = 0;
		UINT height = 0;

		double At(UINT x, UINT y, int colour) const
		{
			return pixels[(static_cast<size_t>(y) * width + x) * kBytesPerPixel + colour];
		}
	};

	// A colour as the blocks have it: 5 bits for red, 6 for green, 5 for blue.
	void ReadColour(uint32_t bits, int (&colour)[kColours])
	{
		colour[2] = (bits >> 11) * 255 / 31;
		colour[1] = (bits >> 5 & 63) * 255 / 63;
		colour[0] = (bits & 31) * 255 / 31;
	}

	// Unpacks a block. In DXT1 the order of its two colours says whether it has only one mixed colour, and black.
	void ReadBlock(const uint8_t* block, bool isDxt1, Picture& picture, UINT left, UINT top)
	{
		const uint32_t first = block[0] | block[1] << 8;
		const uint32_t second = block[2] | block[3] << 8;
		const uint32_t choices = block[4] | block[5] << 8 | block[6] << 16 | static_cast<uint32_t>(block[7]) << 24;
		int colours[4][kColours];
		ReadColour(first, colours[0]);
		ReadColour(second, colours[1]);
		const bool twoMixed = !isDxt1 || first > second;
		for (int i = 0; i < kColours; ++i)
		{
			const int a = colours[0][i];
			const int b = colours[1][i];
			colours[2][i] = twoMixed ? (2 * a + b) / 3 : (a + b) / 2;
			colours[3][i] = twoMixed ? (a + 2 * b) / 3 : 0;
		}
		for (UINT point = 0; point < kBlockSize * kBlockSize; ++point)
		{
			const UINT x = left + point % kBlockSize;
			const UINT y = top + point / kBlockSize;
			uint8_t* const pixel = &picture.pixels[(static_cast<size_t>(y) * picture.width + x) * kBytesPerPixel];
			for (int i = 0; i < kColours; ++i)
				pixel[i] = static_cast<uint8_t>(colours[choices >> (2 * point) & 3][i]);
		}
	}

	bool Unpack(IDirect3DTexture9* texture, Picture& picture)
	{
		D3DSURFACE_DESC about;
		if (!texture || FAILED(texture->GetLevelDesc(0, &about)))
			return false;
		const bool isDxt1 = about.Format == D3DFMT_DXT1;
		if ((!isDxt1 && about.Format != D3DFMT_DXT5) || about.Width % kBlockSize || about.Height % kBlockSize)
			return false;
		D3DLOCKED_RECT locked;
		if (FAILED(texture->LockRect(0, &locked, nullptr, D3DLOCK_READONLY)))
			return false;
		picture.width = about.Width;
		picture.height = about.Height;
		picture.pixels.assign(static_cast<size_t>(about.Width) * about.Height * kBytesPerPixel, 255);
		const size_t beforeColours = isDxt1 ? 0 : kTransparencyBytes;
		const size_t blockBytes = beforeColours + kColourBytes;
		for (UINT row = 0; row < about.Height / kBlockSize; ++row)
		{
			const uint8_t* block = static_cast<const uint8_t*>(locked.pBits) + static_cast<size_t>(row) * locked.Pitch;
			for (UINT column = 0; column < about.Width / kBlockSize; ++column, block += blockBytes)
				ReadBlock(block + beforeColours, isDxt1, picture, column * kBlockSize, row * kBlockSize);
		}
		texture->UnlockRect(0);
		return true;
	}

	// A place between two points of the source.
	struct Between
	{
		UINT first;
		UINT second;
		double share;  // of the second one
	};

	Between PlaceIn(UINT sourceSize, UINT point, UINT size)
	{
		const double place = (std::max)(0.0, (point + 0.5) * sourceSize / size - 0.5);
		const UINT first = static_cast<UINT>(place);
		return {first, (std::min)(first + 1, sourceSize - 1), place - first};
	}

	uint32_t MixedPixel(const Picture& picture, const Between& across, const Between& down)
	{
		uint32_t pixel = kOpaque;
		for (int i = kColours - 1; i >= 0; --i)
		{
			const auto along = [&](UINT y) {
				const double left = picture.At(across.first, y, i);
				return left + (picture.At(across.second, y, i) - left) * across.share;
			};
			const double upper = along(down.first);
			const double lower = along(down.second);
			pixel = pixel << 8 | static_cast<uint32_t>(upper + (lower - upper) * down.share + 0.5);
		}
		return pixel;
	}
}

bool CopyGamePicture(IDirect3DTexture9* source, IDirect3DTexture9* target, UINT width, UINT height)
{
	Picture picture;
	D3DLOCKED_RECT locked;
	if (!Unpack(source, picture) || FAILED(target->LockRect(0, &locked, nullptr, 0)))
		return false;
	for (UINT y = 0; y < height; ++y)
	{
		uint8_t* const start = static_cast<uint8_t*>(locked.pBits) + static_cast<size_t>(y) * locked.Pitch;
		uint32_t* const row = reinterpret_cast<uint32_t*>(start);
		const Between down = PlaceIn(picture.height, y, height);
		for (UINT x = 0; x < width; ++x)
			row[x] = MixedPixel(picture, PlaceIn(picture.width, x, width), down);
	}
	target->UnlockRect(0);
	return true;
}

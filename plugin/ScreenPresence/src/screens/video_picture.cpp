// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See video_picture.h.
#include "video_picture.h"

#include "../faces/drawing/smaller_copies.h"
#include "game_picture.h"

#include <cstring>

namespace
{
	// From further away the graphics card has to leave out points of a picture. A face looks good even so, but scan lines
	// would become a pattern that isn't there: then the texture gets smaller copies.
	constexpr int kLevelsWithScanLines = 4;

	int LevelsBehind(const std::optional<VideoPicture::Glass>& glass)
	{
		return glass && crt_glass::LookOf(glass->kind).scanLines > 0 ? kLevelsWithScanLines : 1;
	}
}

const char* VideoPicture::Show(const ClipPlayer& player, bool isNew, const std::optional<Glass>& glass)
{
	if (!player.Active())
		return "finished";
	const bool toFill = glass ? LayGlassOver(player, isNew, *glass) : isNew;
	const PixelBuffer& pixels = glass ? behindGlass_ : player.Pixels();
	// If the next clip has another size, or a setting has changed, a picture from before can still arrive: that is left
	// out.
	const int levels = LevelsBehind(glass);
	const bool fits = pixels.size() == face::BytesOfLevels(player.Width(), player.Height(), levels);
	if (toFill && fits && !Fill(pixels, player.Width(), player.Height(), levels))
		return "no texture";
	// in every frame, because the game may have loaded its picture again
	if (texture_.HasPicture() && texture_.Apply() == 0)
		return "screen unloaded";
	return nullptr;
}

// Hands a new picture to the thread that lays the glass over it, and takes back what is ready. Returns whether
// behindGlass_ is new.
bool VideoPicture::LayGlassOver(const ClipPlayer& player, bool isNew, const Glass& glass)
{
	if (isNew)
		glassWorker_.SetPicture(player.Pixels(), player.Width(), player.Height(), glass.kind, LevelsBehind(glass));
	if (glass.newView)
		glassWorker_.SetView(*glass.newView);
	return glassWorker_.Take(behindGlass_);
}

bool VideoPicture::Fill(const PixelBuffer& pixels, UINT width, UINT height, UINT levels)
{
	if (part_ == Part::kRightHalf)
		return FillRightHalf(pixels, width, height);
	if (!texture_.EnsureSize(width, height, levels))
		return false;
	texture_.Upload(pixels);
	return true;
}

// The first time, the whole texture gets the game's picture, before ours takes its place.
bool VideoPicture::FillRightHalf(const PixelBuffer& pixels, UINT width, UINT height)
{
	if (!hasLeftHalf_)
	{
		auto* const gamePicture = static_cast<IDirect3DTexture9*>(texture_.GameTexture());
		if (!gamePicture || !texture_.EnsureSize(width * 2, height) ||
		    !CopyGamePicture(gamePicture, texture_.Texture(), width * 2, height))
			return false;
		hasLeftHalf_ = true;
	}
	const RECT right = {static_cast<LONG>(width), 0, static_cast<LONG>(width * 2), static_cast<LONG>(height)};
	D3DLOCKED_RECT locked;
	if (FAILED(texture_.Texture()->LockRect(0, &locked, &right, 0)))
		return false;
	const size_t rowBytes = static_cast<size_t>(width) * kBytesPerPixel;
	for (UINT y = 0; y < height; ++y)
		memcpy(static_cast<uint8_t*>(locked.pBits) + static_cast<size_t>(y) * locked.Pitch, &pixels[y * rowBytes],
		       rowBytes);
	texture_.Texture()->UnlockRect(0);
	texture_.CountUpload();
	return true;
}

void VideoPicture::GiveBack()
{
	glassWorker_.Discard();
	texture_.Restore();
}

void VideoPicture::Free()
{
	glassWorker_.Discard();
	texture_.Free();
	hasLeftHalf_ = false;
}

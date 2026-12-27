// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See sprite_painting.h.
#include "sprite_painting.h"

#include <algorithm>
#include <cstring>

namespace face
{
void Canvas::SetArea(int x, int y, int width, int height)
{
	x_ = x;
	y_ = y;
	width_ = width;
	height_ = height;
}

void Canvas::Clear()
{
	points_.assign(static_cast<size_t>(width_) * height_ * kNumbersPerPoint, 0);
}

void Copy(Canvas& canvas, const Sprite& sprite, int right, int down)
{
	const size_t rowBytes = sprite.Stride() * sizeof(uint16_t);
	for (int y = 0; y < sprite.height; ++y)
	{
		const uint16_t* from = sprite.points + static_cast<size_t>(y) * sprite.Stride();
		memcpy(canvas.PointAt(sprite.x + right, sprite.y + down + y), from, rowBytes);
	}
}

void LayOver(Canvas& canvas, const Sprite& sprite, int right, int down)
{
	const __m128i allBits = _mm_set1_epi16(-1);
	for (int y = 0; y < sprite.height; ++y)
	{
		uint16_t* to = canvas.PointAt(sprite.x + right, sprite.y + down + y);
		const uint16_t* from = sprite.points + static_cast<size_t>(y) * sprite.Stride();
		int x = 0;
		for (; x + 4 <= sprite.width; x += 4, to += 8, from += 8)
		{
			const __m128i points = _mm_loadu_si128(reinterpret_cast<const __m128i*>(from));
			const __m128i cover = _mm_shufflehi_epi16(_mm_shufflelo_epi16(points, _MM_SHUFFLE(3, 3, 1, 1)),
			                                          _MM_SHUFFLE(3, 3, 1, 1));
			const __m128i under = _mm_mulhi_epu16(_mm_loadu_si128(reinterpret_cast<const __m128i*>(to)),
			                                      _mm_xor_si128(cover, allBits));
			_mm_storeu_si128(reinterpret_cast<__m128i*>(to), _mm_adds_epu16(points, under));
		}
		for (; x < sprite.width; ++x, to += kNumbersPerPoint, from += kNumbersPerPoint)
		{
			const uint32_t left = kOpaque - from[1];
			to[1] = static_cast<uint16_t>(from[1] + (to[1] * left >> 16));
			to[0] = static_cast<uint16_t>(from[0] + (to[0] * left >> 16));
		}
	}
}

void LayOverRow(uint16_t* row, const uint16_t* points, int count)
{
	for (int x = 0; x < count; ++x)
		row[x] = static_cast<uint16_t>(points[x * 2] + (row[x] * (kOpaque - points[x * 2 + 1]) >> 16));
}

const PointMixer& PointMixer::Shared()
{
	static const PointMixer mixer;
	return mixer;
}

PointMixer::PointMixer()
{
	for (int v = 0; v < kSteps; ++v)
		for (int u = 0; u < kSteps; ++u)
		{
			// upper left, upper right, lower left, lower right; together 65536
			const int weights[4] = {(kSteps - u) * (kSteps - v) * 16, u * (kSteps - v) * 16, (kSteps - u) * v * 16,
			                        u * v * 16};
			for (int k = 0; k < 8; ++k)
				weights_[v * kSteps + u][k] = static_cast<uint16_t>((std::min)(weights[k / 2], 65535));
		}
}
}

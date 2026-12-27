// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Puts cut-out drawings on top of each other. Everything here is grey, and each point has two numbers: how bright it is
// (times 256, and already multiplied by its cover), and how much it covers what is behind it (0 to kOpaque). Colours
// come last (face_colours.h).
//
// These are the innermost loops of every drawing. Those that are used within loops of other files are inline for that
// reason.
#pragma once

#include "../face_limits.h"

#include <emmintrin.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace face
{
constexpr uint32_t kOpaque = 65535;
constexpr int kNumbersPerPoint = 2;  // brightness, cover

// A cut-out drawing, and where it belongs in the picture.
struct Sprite
{
	int x = 0;
	int y = 0;
	int width = 0;
	int height = 0;
	const uint16_t* points = nullptr;  // rows of brightness and cover; null: there is nothing to draw

	// How many numbers one row has.
	int Stride() const { return width * kNumbersPerPoint; }
};

// The part of the picture in which a head is put together, upright and in its usual place.
class Canvas
{
public:
	void SetArea(int x, int y, int width, int height);

	// Makes all of it see-through.
	void Clear();

	// Where it is in the picture, and how large.
	int X() const { return x_; }
	int Y() const { return y_; }
	int Width() const { return width_; }
	int Height() const { return height_; }

	// All of its points, row by row, and how many numbers one row has.
	const uint16_t* Points() const { return points_.data(); }
	int Stride() const { return width_ * kNumbersPerPoint; }

	// x, y: a place in the picture, which has to be within the area.
	uint16_t* PointAt(int x, int y)
	{
		return points_.data() + (static_cast<size_t>(y - y_) * width_ + (x - x_)) * kNumbersPerPoint;
	}

private:
	int x_ = 0;
	int y_ = 0;
	int width_ = 0;
	int height_ = 0;
	std::vector<uint16_t> points_;
};

// Puts a drawing there in place of what was there. right, down: how far from its usual place.
void Copy(Canvas& canvas, const Sprite& sprite, int right = 0, int down = 0);

// Lays a drawing over what is there.
void LayOver(Canvas& canvas, const Sprite& sprite, int right = 0, int down = 0);

// Lays a row of points (brightness and cover) over a row of the picture, which has only brightness.
void LayOverRow(uint16_t* row, const uint16_t* points, int count);

// Drawings that are turned or moved by parts of a point take each of their points from between four of the original.
// Places in the original are counted in 1/65536 of a point: kFractionBits bits after the point.
constexpr int kFractionBits = 16;
constexpr double kFractionOne = 1 << kFractionBits;

class PointMixer
{
public:
	// The one that all drawings share. Any thread.
	static const PointMixer& Shared();

	// Four neighbouring points mixed: cover in the upper 16 bits, brightness in the lower. point: the upper left one;
	// stride: from it to the one below, in numbers; u, v: the place, of which only the part after the point counts.
	uint32_t Mix(const uint16_t* point, int stride, int u, int v) const
	{
		const __m128i four = _mm_unpacklo_epi64(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(point)),
		                                        _mm_loadl_epi64(reinterpret_cast<const __m128i*>(point + stride)));
		const uint16_t* weights = weights_[(v >> 10 & 63) * kSteps + (u >> 10 & 63)];
		__m128i mixed = _mm_mulhi_epu16(four, _mm_load_si128(reinterpret_cast<const __m128i*>(weights)));
		mixed = _mm_add_epi16(mixed, _mm_srli_si128(mixed, 8));
		mixed = _mm_add_epi16(mixed, _mm_srli_si128(mixed, 4));
		const uint32_t result = static_cast<uint32_t>(_mm_cvtsi128_si32(mixed));
		// each of the four parts is rounded down, but a solid spot has to stay solid
		return (result >> 16) >= kOpaque - 4 ? result | 0xFFFF0000 : result;
	}

private:
	static constexpr int kSteps = 64;  // between two points, in each direction

	PointMixer();

	alignas(16) uint16_t weights_[kSteps * kSteps][8];  // for each place: the weight of each of the 4 x 2 numbers
};

// Whether any of these four neighbours covers something.
inline bool CoversAny(const uint16_t* point, int stride)
{
	return (point[1] | point[3] | point[stride + 1] | point[stride + 3]) != 0;
}

// Lays a mixed point over one of a canvas.
inline void LayOverPoint(uint16_t* point, uint32_t mixed)
{
	const uint32_t left = kOpaque - (mixed >> 16);
	point[0] = static_cast<uint16_t>((mixed & 0xFFFF) + (point[0] * left >> 16));
	point[1] = static_cast<uint16_t>((mixed >> 16) + (point[1] * left >> 16));
}
}

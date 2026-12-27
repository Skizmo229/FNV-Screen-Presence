// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Pictures that the tests look at: read from a texture, and compared with each other.
#pragma once

#include <windows.h>
#include <d3d9.h>

#include <cstddef>
#include <cstdint>
#include <vector>

// Which of the four bytes of a point.
enum Channel
{
	kBlue,
	kGreen,
	kRed
};

constexpr size_t kPointBytes = 4;

struct Picture
{
	int width = 0;
	int height = 0;
	std::vector<uint8_t> points;  // blue, green, red and one that isn't used, row by row

	Picture() = default;
	Picture(int itsWidth, int itsHeight);

	bool IsEmpty() const { return points.empty(); }
	bool operator==(const Picture& other) const { return width == other.width && points == other.points; }

	uint8_t* At(int x, int y) { return &points[(static_cast<size_t>(y) * width + x) * kPointBytes]; }
	const uint8_t* At(int x, int y) const { return &points[(static_cast<size_t>(y) * width + x) * kPointBytes]; }
};

// Reads one level of a texture (0 = the full size). False if that isn't possible, as with the game's own textures,
// which are compressed; the picture stays as it was then.
bool ReadTexture(IDirect3DTexture9* texture, int level, Picture& picture);

// A part of a picture that begins at this point.
Picture Cut(const Picture& whole, int left, int top, int width, int height);

// The same picture, twice as wide and high.
Picture Doubled(const Picture& half);

// Copies a picture into a larger one, every point that is a multiple of `every`: 2 makes it half as large.
void Paste(const Picture& picture, Picture& onto, int left, int top, int every = 1);

// ---- what is seen in it. every: only each so many-th point is looked at, across and down, where that is enough.

// How bright a channel is on average.
double MeanBrightness(const Picture& picture, Channel channel, int every = 1);
double MeanBrightness(const Picture& picture, Channel channel, const RECT& area, int every = 1);

// How much red there is for the green: about 1 for grey, more than 2 for the red of an alert.
double Redness(const Picture& picture, int every = 1);

// By how much two pictures of the same size differ on average, 0 to 255.
double Difference(const Picture& a, const Picture& b, Channel channel, int every = 1);
double Difference(const Picture& a, const Picture& b, Channel channel, const RECT& area, int every = 1);

// How far something in a picture may have moved from where it is looked for.
struct Shift
{
	int left;
	int right;
	int up;
	int down;
};

// The same for a part of `expected` that may be somewhere else in `picture`: where it fits best. atMost: anything
// larger isn't wanted exactly, this number comes instead. That is much faster if there are many pictures to choose
// from.
double SmallestDifference(const Picture& picture, const Picture& expected, Channel channel, const RECT& area,
                          const Shift& shift, int every = 1, double atMost = 255);

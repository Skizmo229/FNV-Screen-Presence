// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Finds out what has moved where between two pictures of a face (the optical flow). face_morph.cpp bends the pictures
// along it, and clip_player.cpp decides with it whether there is time enough for the way.
#pragma once

#include "pixels.h"

#include <algorithm>
#include <cmath>
#include <vector>

// Numbers in rows and columns: how bright a picture is, or how far it moves.
class NumberPlane
{
public:
	NumberPlane() = default;
	NumberPlane(int width, int height) : width_(width), height_(height), values_(static_cast<size_t>(width) * height) {}

	int Width() const { return width_; }
	int Height() const { return height_; }
	std::vector<float>& Values() { return values_; }
	const std::vector<float>& Values() const { return values_; }

	float& At(int x, int y) { return values_[static_cast<size_t>(y) * width_ + x]; }
	float At(int x, int y) const { return values_[static_cast<size_t>(y) * width_ + x]; }

	// Beyond the edges, the number at the edge.
	float Near(int x, int y) const
	{
		return At(std::min(std::max(x, 0), width_ - 1), std::min(std::max(y, 0), height_ - 1));
	}

	// Between four numbers.
	float Between(float x, float y) const
	{
		const int left = static_cast<int>(floorf(x));
		const int top = static_cast<int>(floorf(y));
		const float right = x - left;
		const float low = y - top;
		return (Near(left, top) * (1 - right) + Near(left + 1, top) * right) * (1 - low) +
		       (Near(left, top + 1) * (1 - right) + Near(left + 1, top + 1) * right) * low;
	}

private:
	int width_ = 0;
	int height_ = 0;
	std::vector<float> values_;
};

struct FaceMovement
{
	static constexpr int kCell = 8;  // it is known once for each square of so many pixels

	NumberPlane right;               // how far each of them moves, in pixels
	NumberPlane down;
	float farthestPixels = 0;        // how far the part goes that moves most
	float meanPixels = 0;            // how far the tenth of the picture goes, on average, that moves most
};

// Both pictures have this size. Takes a few tens of milliseconds for a picture of 1728 x 1080: not for the game's
// thread.
FaceMovement FindFaceMovement(const PixelBuffer& from, const PixelBuffer& to, int width, int height);

// The same for his head alone, as a whole: it is shifted, turned or gets larger, but never bent. What his brows, eyes and
// lips do meanwhile isn't in it. For the videos of Mr. House only: it is known where in them his head is.
FaceMovement FindHeadMovement(const PixelBuffer& from, const PixelBuffer& to, int width, int height);

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See picture_view.h.
#include "picture_view.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace crt_glass
{
	namespace
	{
		constexpr float kSamePlace = 0.012f;   // half a degree: a smaller step of the player isn't worth a new picture
		constexpr float kSameRoll = 0.0005f;   // half a point of a picture 1000 points wide

		// Whether it has run a whole number of times, so that it's where it began.
		bool IsWhole(float run)
		{
			return !(fabsf(run - roundf(run)) > kSameRoll);
		}

		bool IsFullSize(float visible)
		{
			return !(fabsf(visible - 1) > kSameRoll);
		}

		// Which of count points of the picture is seen at this one.
		int RolledPoint(int point, int count, float visible, float run)
		{
			const float place = 0.5f + ((point + 0.5f) / count - 0.5f) * visible + run;
			return (std::min)(count - 1, static_cast<int>((place - floorf(place)) * count));
		}
	}

	bool Roll::operator==(const Roll& other) const
	{
		return runAcross == other.runAcross && runDown == other.runDown && visibleWidth == other.visibleWidth &&
		       visibleHeight == other.visibleHeight;
	}

	bool Roll::ChangesPicture() const
	{
		if (!std::isfinite(runAcross + runDown + visibleWidth + visibleHeight))
			return false;  // the game's place of a picture can be anything
		return !(IsWhole(runAcross) && IsWhole(runDown) && IsFullSize(visibleWidth) && IsFullSize(visibleHeight));
	}

	bool View::IsNear(const View& other) const
	{
		return fabsf(fromRight - other.fromRight) < kSamePlace && fabsf(fromAbove - other.fromAbove) < kSamePlace;
	}

	void RollPicture(const uint8_t* picture, uint8_t* result, int width, int height, const Roll& roll)
	{
		const size_t rowBytes = static_cast<size_t>(width) * 4;
		const bool wholeRows = IsFullSize(roll.visibleWidth) && IsWhole(roll.runAcross);
		std::vector<int> columns(width);
		for (int x = 0; x < width; ++x)
			columns[x] = RolledPoint(x, width, roll.visibleWidth, roll.runAcross);
		int lastRow = -1;
		for (int y = 0; y < height; ++y)
		{
			const int row = RolledPoint(y, height, roll.visibleHeight, roll.runDown);
			const uint32_t* from = reinterpret_cast<const uint32_t*>(picture) + static_cast<size_t>(row) * width;
			uint32_t* to = reinterpret_cast<uint32_t*>(result) + static_cast<size_t>(y) * width;
			if (row == lastRow)  // a picture that is stretched shows the same row again
				memcpy(to, to - width, rowBytes);
			else if (wholeRows)
				memcpy(to, from, rowBytes);
			else
				for (int x = 0; x < width; ++x)
					to[x] = from[columns[x]];
			lastRow = row;
		}
	}
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See neckerchief.h. The numbers were chosen by eye. The periods of the waves don't fit into each other, so the
// movement doesn't seem to repeat.
#include "neckerchief.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace face
{
namespace
{
	constexpr int kReach = 40;       // how far it may move, in points
	constexpr int kKnotY = 585;      // the ends turn around the knot
	constexpr int kFrontX = 385;     // to the right of this is its front
	constexpr int kFrontTop = 620;   // from here down that can move
	constexpr double kFrontHeight = 185;
	constexpr double kEndLength = 208;
	constexpr int kWholePicture = kPictureSize << kFractionBits;

	// Where the border between the two ends of the knot is, for each column.
	constexpr CurvePoint kBorderOfEnds[] = {{202, 550}, {248, 555}, {290, 564}, {340, 581}, {408, 585}};

	// A wave that takes so many seconds.
	double Wave(double time, double periodSeconds, double shift)
	{
		return sin(2 * kPi * time / periodSeconds + shift);
	}
}

void Neckerchief::Hang(const Pose& pose)
{
	if (!sprite_.points)
		return;
	time_ = pose.time;
	frontPush_ = pose.hanging.neckerchiefFront;
	wind_ = 0.65 + 0.35 * sin(2 * kPi * time_ / 9.7);
	const double push = pose.hanging.neckerchiefKnot;
	for (int x = 0; x < kKnotX; ++x)
	{
		const double outward = (std::min)((kKnotX - x) / kEndLength, 1.2);  // 0 at the knot, 1 at the tips
		const double much = pow(outward, 0.6);
		KnotEnds& ends = ends_[x];
		ends.middle = static_cast<float>(Curve(kBorderOfEnds).ValueAt(x));
		ends.sharpness = static_cast<float>(0.5 / (4 + 20 * outward));
		ends.upperTurn = static_cast<float>(much * (0.045 * wind_ * Wave(time_, 2.3, -2.2 * outward) + push));
		// written out, because adding the two shifts first would round differently
		ends.lowerTurn = static_cast<float>(
			much * (0.04 * wind_ * sin(2 * kPi * time_ / 2.9 - 2.2 * outward + 2) + push));
	}
}

bool Neckerchief::Touches(int y) const
{
	return sprite_.points && y >= sprite_.y - kReach && y < sprite_.y + sprite_.height + kReach;
}

const uint16_t* Neckerchief::Row(int y)
{
	memset(row_, 0, sizeof(row_));
	const PointMixer& mixer = PointMixer::Shared();
	const double low = std::clamp((y - kFrontTop) / kFrontHeight, 0.0, 1.2);
	const double blownRight = 5 * wind_ * Wave(time_, 3.9, -1.6 * low);
	const float frontRight = static_cast<float>(pow(low, 1.4) * (blownRight + frontPush_));
	const float frontDown = static_cast<float>(1.4 * pow(low, 1.5) * Wave(time_, 3.1, 1));
	const int stride = sprite_.Stride();
	const int first = (std::max)(0, sprite_.x - kReach);
	const int end = (std::min)(kPictureSize, sprite_.x + sprite_.width + kReach);
	for (int x = first; x < end; ++x)
	{
		float right = x > kFrontX ? frontRight : 0;
		float down = x > kFrontX ? frontDown : 0;
		if (x < kKnotX)
		{
			const KnotEnds& ends = ends_[x];
			float lower = std::clamp((y - ends.middle) * ends.sharpness + 0.5f, 0.0f, 1.0f);
			lower = lower * lower * (3 - 2 * lower);  // soft at both ends
			const float turn = ends.upperTurn + (ends.lowerTurn - ends.upperTurn) * lower;
			right -= turn * (y - kKnotY);
			down -= turn * (kKnotX - x);
		}
		// the size of the picture is added so that cutting off the fraction always rounds down
		const int u = static_cast<int>((x - right - sprite_.x + kPictureSize) * 65536.0f) - kWholePicture;
		const int v = static_cast<int>((y - down - sprite_.y + kPictureSize) * 65536.0f) - kWholePicture;
		const int column = u >> kFractionBits;
		const int line = v >> kFractionBits;
		if (static_cast<unsigned>(column) >= static_cast<unsigned>(sprite_.width - 1) ||
		    static_cast<unsigned>(line) >= static_cast<unsigned>(sprite_.height - 1))
			continue;
		const uint16_t* point = sprite_.points + static_cast<size_t>(line) * stride + column * kNumbersPerPoint;
		const uint32_t mixed = mixer.Mix(point, stride, u, v);
		row_[x * 2] = static_cast<uint16_t>(mixed);
		row_[x * 2 + 1] = static_cast<uint16_t>(mixed >> 16);
	}
	return row_;
}
}

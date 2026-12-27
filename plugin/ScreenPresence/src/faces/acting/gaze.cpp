// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See gaze.h.
#include "gaze.h"

#include <algorithm>

namespace face
{
namespace
{
	constexpr int kFastest = 2;           // so many steps to a side the eyes go from one drawing to the next
	constexpr double kStopInMiddle = 0.3;  // how often
}

void FollowingEyes::GoTowards(int side)
{
	side_ += std::clamp(side - side_, -kFastest, kFastest);
}

Eyes FollowingEyes::Open() const
{
	static constexpr Eyes kDrawings[2 * kFarthestSide + 1] = {
		kEyesFarLeft, kEyesLeft, kEyesHalfLeft, kEyesOpen, kEyesHalfRight, kEyesRight, kEyesFarRight};
	return kDrawings[std::clamp(side_, -kFarthestSide, kFarthestSide) + kFarthestSide];
}

Eyes FollowingEyes::Narrowed() const
{
	return side_ < 0 ? kEyesNarrowLeft : side_ > 0 ? kEyesNarrowRight : kEyesLazy;
}

void Scan::LookElsewhere(double chance)
{
	if (side)
		lastSide = side;
	side = side && chance < kStopInMiddle ? 0 : -lastSide;
}
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See head_movement.h.
#include "head_movement.h"

#include <cmath>

namespace face
{
namespace
{
	constexpr double kStillMissing = 0.6;  // of what was missing in the drawing before

	constexpr double kSwayDegrees = 0.5;
	constexpr double kSwaySeconds = 5.3;
	constexpr double kSwayDown = 0.8;  // in points
	constexpr double kSwayDownSeconds = 3.1;

	void MoveSoftly(double& place, double& missing, double wanted, bool starts)
	{
		if (starts)
			missing = place - wanted;
		missing *= kStillMissing;
		place = wanted + missing;
	}
}

void HeadMovement::Jerk(const Head& by)
{
	missing_.leanDegrees += by.leanDegrees;
	missing_.right += by.right;
	missing_.down += by.down;
	place_.leanDegrees += by.leanDegrees;
	place_.right += by.right;
	place_.down += by.down;
}

Head HeadMovement::Next(const Head& wanted, double time)
{
	MoveSoftly(place_.leanDegrees, missing_.leanDegrees, wanted.leanDegrees, startsSoftly_);
	MoveSoftly(place_.right, missing_.right, wanted.right, startsSoftly_);
	MoveSoftly(place_.down, missing_.down, wanted.down, startsSoftly_);
	startsSoftly_ = false;
	Head head = place_;
	head.leanDegrees += kSwayDegrees * sin(2 * kPi * time / kSwaySeconds);
	head.down += kSwayDown * sin(2 * kPi * time / kSwayDownSeconds);
	return head;
}
}

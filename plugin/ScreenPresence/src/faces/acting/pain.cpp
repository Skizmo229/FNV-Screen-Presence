// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See pain.h.
#include "pain.h"

namespace face
{
namespace
{
	constexpr int kSecondJerkAfter = 4;  // drawings after the first one, when he is hit hard
	constexpr double kSwingsBack = -0.6;  // the second jerk goes the other way, not as far

	constexpr Head kJerk = {3.4, 15, 9};
	constexpr Head kHardJerk = {6, 26, 14};

	constexpr Brow kPainedBrow = {-7, 2};
	constexpr int kPainedHatUp = 8;
}

bool Pain::Hit(int way, bool hard)
{
	if (!hard && IsFelt())
		return false;
	stepsLeft_ = hard ? kHardHitSteps : kHitSteps;
	jerksLeft_ = hard ? 2 : 1;
	isHard_ = hard;
	way_ = way;
	return true;
}

void Pain::Show(Expression& expression, bool speaks, bool wearsHat) const
{
	if (!speaks || isHard_)
		expression.mouth = kGrim + kMouthTeeth;
	if (IsWideOpen(expression.mouth))
		expression.eyes = kEyesStern;
	else
		expression.eyes = stepsLeft_ > 1 ? kEyesShut : kEyesHalf;
	expression.brows.left = wearsHat ? Brow{kPainedHatUp, -way_} : kPainedBrow;
	expression.brows.right = kPainedBrow;
}

bool Pain::Jerks(Head& by)
{
	const bool isFirst = stepsLeft_ == (isHard_ ? kHardHitSteps : kHitSteps);
	const bool isSecond = stepsLeft_ == kHardHitSteps - kSecondJerkAfter;
	if (!jerksLeft_ || (!isFirst && !isSecond))
		return false;
	const Head& jerk = isHard_ ? kHardJerk : kJerk;
	const double way = isHard_ && jerksLeft_ == 1 ? kSwingsBack * way_ : way_;
	by = {jerk.leanDegrees * way, jerk.right * way, jerk.down};
	--jerksLeft_;
	return true;
}

void Pain::Pass()
{
	if (stepsLeft_ > 0)
		--stepsLeft_;
}
}

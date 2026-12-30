// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See view_follower.h.
#include "view_follower.h"

#include <cmath>

namespace crt_glass
{
	namespace
	{
		constexpr double kStepSeconds = 0.04;    // from one step towards the player to the next, at least
		constexpr double kFollowSeconds = 0.13;  // after that long, about two thirds of the way are done
	}

	bool ViewFollower::Follow(const View& target, double now)
	{
		const bool changesAtOnce = !(target.roll == current_.roll) || target.cracks != current_.cracks;
		current_.roll = target.roll;
		current_.cracks = target.cracks;
		if (now - steppedAt_ < kStepSeconds && now >= steppedAt_)
			return changesAtOnce;
		// the first time it's still seen from the front
		const float part = steppedAt_ > 0 ? static_cast<float>(1 - exp(-fabs(now - steppedAt_) / kFollowSeconds)) : 0;
		steppedAt_ = now;
		current_.fromRight += (target.fromRight - current_.fromRight) * part;
		current_.fromAbove += (target.fromAbove - current_.fromAbove) * part;
		if (current_.IsNear(drawn_))
			return changesAtOnce;
		drawn_ = current_;
		return true;
	}
}

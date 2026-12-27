// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See look_timer.h.
#include "look_timer.h"

namespace
{
	constexpr double kSecondsBetween = 0.25;

	// If the next time is further away than this, the clock has been set back. In the game it never is, but each of the
	// tests has a clock of its own.
	constexpr double kClockSetBack = 5;
}

bool LookTimer::IsDue(double now)
{
	if (now < nextAt_ && now >= nextAt_ - kClockSetBack)
		return false;
	nextAt_ = now + kSecondsBetween;
	return true;
}

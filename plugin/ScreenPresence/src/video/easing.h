// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// How a movement gets under way and comes to rest.
#pragma once

#include <algorithm>

// From 0 to 1 while x goes from 0 to 1, slowly at both ends. Stays at 0 before that, and at 1 after it.
inline float Ease(double x)
{
	const float t = static_cast<float>(std::clamp(x, 0.0, 1.0));
	return t * t * (3 - 2 * t);
}

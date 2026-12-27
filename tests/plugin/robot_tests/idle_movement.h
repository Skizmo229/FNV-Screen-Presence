// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What the usual idle movement of a Securitron does to its screen in the original game: the picture rolls and is
// squashed, the light of the glass drops, and it crackles. Measured in the game's file mtidle.kf.
#pragma once

#include "engine/picture_place.h"

#include <vector>

namespace idle_movement
{
	constexpr double kSeconds = 13.3;  // then it begins anew

	// Where it wants the picture, and how much the glass is to shine, so many seconds after its beginning.
	engine::Placement PlaceAt(double seconds);
	float LightAt(double seconds);

	// When it crackles.
	const std::vector<double>& CrackleTimes();

	// Whether a picture is clearly somewhere else than at rest. In the movement it is never quite at rest.
	bool IsAway(const engine::Placement& place, double tolerance = 0.05);
}

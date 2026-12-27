// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// From where the player looks at a screen: for the eyes of a robot, which follow the player, and for the light on the
// curved glass, which changes as the player walks around it.
#pragma once

namespace engine
{
	// Where the player is, seen from a robot's glass, and where the robot looks itself. Degrees.
	struct PlayerView
	{
		float distance;
		float yaw;    // how far to the robot's right the player stands (negative: left); 0 = in front of the screen
		float up;     // how far above the middle of the screen the player's eyes are
		float aside;  // how far its body is turned to its right, away from where the robot stands facing
	};

	// The same angle between -180 and 180 degrees.
	float NormalizeDegrees(float degrees);

	// Sees the player from a robot, or from a screen on a wall. False if that isn't possible: there is no player, or
	// the result is no number. Not guarded.
	bool ViewFrom(const void* ref, PlayerView& view);

	// From where the player looks at the glass of a robot, or of one of the big screens on a wall: how far from its
	// right, as the player sees it, and how far from above. 1 = 45 degrees. False if it can't be told; the results may
	// be anything then. Guarded.
	bool GlassAngles(const void* ref, bool bigScreen, float& right, float& above);
}

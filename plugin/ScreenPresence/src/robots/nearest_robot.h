// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The robot closest to the player. Only its glass changes as the player walks around it: each step of that means
// drawing the picture again (glass/view_follower.h), so it isn't done for all of them.
#pragma once

#include "../glass/picture_view.h"

#include <cstdint>

class NearestRobot
{
public:
	// Once per frame, before the robots offer themselves: the nearest of those that did so in the last frame counts
	// now.
	void BeginFrame();

	// Every robot whose picture is drawn live offers itself, in every frame. distance: from the player; negative if it
	// isn't known.
	void Offer(uint32_t robot, float distance);

	// From where the player looks at the glass of this robot, if it is the closest one; else from the front.
	crt_glass::View ViewOf(uint32_t robot, const void* ref) const;

private:
	static constexpr float kFarthest = 1500;  // 21 m; the glass of a robot further away doesn't change

	uint32_t nearest_ = 0;  // 0 = none
	uint32_t next_ = 0;     // the nearest that has offered itself in this frame
	float nextDistance_ = kFarthest;
};

extern NearestRobot g_nearestRobot;

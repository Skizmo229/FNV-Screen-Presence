// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Eyes that follow something: the player, or the way that the robot turns to. They go there in steps, as in a cartoon.
#pragma once

#include "../face_limits.h"

namespace face
{
// How far to a side of the picture eyes can look: to the left it is negative.
constexpr int kFarthestSide = 3;

// Where his eyes should go. His robot says it before every drawing (robots/robot_senses.h).
struct Gaze
{
	int side = 0;          // -kFarthestSide to kFarthestSide
	int up = 0;            // 1 is up, -1 is down
	bool follows = false;  // the player is there
	bool aside = false;    // his body turns, or has turned, to look over there
};

// The eyes on their way.
class FollowingEyes
{
public:
	// One step in that direction.
	void GoTowards(int side);

	// How far to a side they look now.
	int Side() const { return side_; }

	// The drawing of open eyes that look there.
	Eyes Open() const;

	// The same with narrowed eyes; kEyesLazy if they look straight ahead.
	Eyes Narrowed() const;

private:
	int side_ = 0;
};

// Looking from one side to the other, now and then with a short stop in the middle: as somebody does who is suspicious.
struct Scan
{
	int side = 0;      // -1, 0 or 1: to which side he looks now
	int lastSide = 1;  // and to which he did before the middle

	// On to the next place. chance: a random number from 0 to 1.
	void LookElsewhere(double chance);
};
}

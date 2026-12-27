// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Where the eyes of a robot go: to the player, or along with its body when the game lets it look around. The faces move
// their eyes there in steps (faces/acting/gaze.h).
#pragma once

#include "../engine/player_view.h"
#include "../faces/acting/gaze.h"

class RobotGaze
{
public:
	// Every face::kStepSeconds. view: how the robot sees the player now; passed: seconds since the last time; fights:
	// then it looks at the player, whatever its body does. Nothing, if the settings say so.
	face::Gaze Next(const engine::PlayerView& view, double passed, bool fights, double now);

private:
	bool IsTurned(bool fights);
	face::Gaze LookAlong(double now);
	bool CanSee(const engine::PlayerView& view);
	face::Gaze LookAtPlayer(const engine::PlayerView& view);

	// ---- its body
	double turn_ = 0;           // degrees to its right, away from where it stands facing
	double turnSpeed_ = 0;      // evened out, in degrees a second
	bool isTurned_ = false;
	int roamingSide_ = 2;       // so far to that side its eyes look while it stays turned
	double roamAt_ = 0;

	// ---- the player
	bool follows_ = false;
	int side_ = 0;
	int up_ = 0;
};

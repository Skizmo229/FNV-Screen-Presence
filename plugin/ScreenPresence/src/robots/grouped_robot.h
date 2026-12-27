// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// One robot of a group, as long as it is near the player: everything that is known about it. RobotGroup puts the parts
// together; each of them does one job and is described in a file of its own.
#pragma once

#include "red_alert.h"
#include "robot_senses.h"
#include "simple_acting.h"
#include "siren_turn.h"

#include <cstdint>
#include <vector>

namespace engine
{
	class TextureCopy;
}
class SmokeScreen;

struct GroupedRobot
{
	static constexpr int kScreenOn = -1;

	uint32_t id = 0;
	void* ref = nullptr;
	float distance = 0;       // from the player
	bool isFound = false;     // in the last look around
	bool isNew = true;        // it has only just come into sight: what it does already isn't news
	bool isDown = false;      // dead, or switched off
	double stepsAt = 0;       // when it is its turn for the next drawing

	RobotSenses senses;
	RedAlert alert;
	SirenTurn siren;

	// ---- what it does as long as it isn't drawn live
	ColourTurn colour;
	SimpleActing acting;
	int offStep = kScreenOn;  // how far its screen has gone off: 0 to face::kOffSteps - 1

	// ---- its screen
	engine::TextureCopy* copy = nullptr;  // its own; null while the game's picture is on it
	bool isLive = false;                  // it showed a live drawing in the last frame
	SmokeScreen* smokeScreen = nullptr;   // if it has one of its own (group_smoke.h)
	double smokeAhead = 0;                // so many seconds its smoke is ahead of the time: no two have the same
};

using GroupedRobots = std::vector<GroupedRobot>;

// The robot with this id; null if it isn't among them.
GroupedRobot* RobotWith(GroupedRobots& robots, uint32_t id);

// The one nearest to the player that isn't down; null if there is none.
GroupedRobot* NearestAwake(GroupedRobots& robots);

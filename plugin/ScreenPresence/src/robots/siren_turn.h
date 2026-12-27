// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// When the siren of one robot chirps (effects/sound_effects.h plays it): something has alerted it, or a fight begins.
// Many at once would be a noise, so they go one after the other, and only the first few of them.
#pragma once

#include "robot_limits.h"

#include <cstdint>

class SirenTurn
{
public:
	// What the robot does now. canChirp: its siren may chirp because of that; not for what was so already when it came
	// into sight.
	void Notice(bool fights, bool isAlerted, bool canChirp, double now);

	// Every frame: chirps when it is this robot's turn, unless it is down or gone by then. kind: for the log.
	void Chirp(const char* kind, uint32_t id, void* ref, bool isDown, double now);

private:
	void TakeTurn(const char* reason, double now);

	bool wasAlerted_ = false;
	double foughtAt_ = kLongAgo;
	double lastTurn_ = kLongAgo;  // when it chirped, or will
	double chirpsAt_ = 0;         // 0: it has no turn
	const char* reason_ = "";
};

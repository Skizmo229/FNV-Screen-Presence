// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The light of the pictures on the big screens. In the game's animations it drops by a few percent all the time. How
// far it drops is up to the setting BigScreenFlicker; at 100, the usual, nothing of the game is touched.
#pragma once

#include "../engine/controller_stand_in.h"
#include "look_timer.h"
#include "stand_in_pool.h"

#include <cstddef>

class BigScreenLight
{
public:
	// Every frame, before the game moves its animations on. now: in seconds.
	void Frame(double now);

	// The game has all of its lights back.
	void Leave();

	// How many lights are taken from the game now.
	size_t Count() const { return lights_.Count(); }

private:
	void Look();
	bool Has(const void* material) const;
	void Drop(size_t index);

	StandInPool<engine::LightStandIn> lights_;
	LookTimer lookTimer_;
};

extern BigScreenLight g_bigScreenLight;

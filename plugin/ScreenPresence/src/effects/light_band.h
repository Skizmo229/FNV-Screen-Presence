// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The band of light that runs over the pictures on the big screens. The game starts its animations anew with every line
// that is said there, and each time the band jumps back to where it began: the whole screen gets darker or lighter in
// a moment (seen in the game). Here it runs on, as fast as the animation that plays wants it.
#pragma once

#include "../engine/picture_place.h"
#include "look_timer.h"
#include "stand_in_pool.h"

#include <cstddef>

class LightBand
{
public:
	// Every frame, before the game moves its animations on. now: in seconds.
	void Frame(double now);

	// The game has all bands back.
	void Leave();

	// How many bands are taken from the game now.
	size_t Count() const { return bands_.Count(); }

private:
	struct Band
	{
		engine::PicturePlace place;
		float wanted = 0;  // where the animation wanted it in the last frame,
		float step = 0;    // and how far that was from the frame before
		float shown = 0;
	};

	void Look();
	bool Has(const void* texturing) const;
	void Drop(size_t index);
	static void MoveOn(Band& band);

	StandInPool<Band> bands_;
	LookTimer lookTimer_;
};

extern LightBand g_lightBand;

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The idle movements of an actor ("idles"): which one plays, which one the game would choose, and starting one. The
// big screens on the walls are actors too: which face they show is a matter of the idle that plays. Every function is
// guarded, and works only for an actor near the player: the others have no animations.
#pragma once

#include <cstdint>

namespace engine
{
	// The ids of the idles on an actor; 0 = none.
	struct Idles
	{
		uint32_t playing = 0;
		uint32_t next = 0;  // waits for the end of the other one
	};

	// What plays on this actor. Nothing if it can't be told.
	Idles IdlesOn(void* actor);

	// The idle that the game would choose for it now, as its script command PickIdle does; 0 = none.
	uint32_t PickIdle(void* actor);

	// Plays an idle at once. stopFirst: ends the one that plays before that. False if it isn't possible.
	bool PlayIdle(void* actor, uint32_t id, bool stopFirst);
}

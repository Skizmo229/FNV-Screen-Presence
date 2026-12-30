// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// How an actor is: calm, fighting or dead, suspicious, and how much of its life is left. The robots are actors, and so
// are the big screens on the walls. Only IsDown is guarded.
#pragma once

#include "game_data.h"

namespace engine
{
	enum class ActorState
	{
		kCalm,
		kFighting,
		kDown,  // dying, dead or knocked out
	};

	// Whether a reference is a creature, as all robots are. Only of these the functions below may be asked.
	bool IsCreature(const void* ref);

	// What this actor does.
	ActorState StateOf(const void* actor);

	// The same for those of them that are here: fighting if one of them is, else down if one of them is.
	ActorState StateOf(IdList ids);

	// Whether a reference is a creature that is dying, dead or knocked out.
	bool IsDown(const void* ref);

	// Whether an actor looks for something that made it suspicious, or has drawn its weapon for another reason.
	bool IsAlerted(const void* actor);

	// How much of its life an actor has left, 0 to 1.
	float HealthOf(void* actor);

	// How much is left of a robot's screen, 0 to 1: the game counts that by itself, as for a head. 0 = crippled.
	float ScreenConditionOf(void* robot);
}

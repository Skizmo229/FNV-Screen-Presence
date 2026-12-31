// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The part of xNVSE that tells plugins whom a magic effect hits, and three effects: those of the pulse weapons, and one
// that means nothing to the plugin.
#pragma once

#include "game_object.h"

namespace made_up_game
{
	class MagicEffects
	{
	public:
		// The plugin asks for these events.
		MagicEffects();

		GameObject pulse;
		GameObject otherPulse;
		GameObject fire;

		// Whether the plugin wants to know about hits.
		static bool AreHeard();

		// Somebody is hit by an effect.
		void Hit(GameObject& actor, GameObject& effect);
	};
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Whom a pulse weapon has hit. The game tells its scripts about every magic effect that hits somebody
// (OnMagicEffectHit), and xNVSE passes that on to plugins. All pulse weapons have an effect in common
// (kPulseEffects in game_data.h), so nothing has to be known about the weapons themselves.
#pragma once

#include "../nvse/nvse_plugin_api.h"

#include <cstdint>
#include <vector>

namespace engine
{
	// Remembers whom to ask for events. Only while xNVSE loads the plugin.
	void FindEvents(const NVSEInterface& nvse);

	// Begins to listen, once the game has loaded its data. False if this xNVSE can't tell.
	bool ListenForPulses();

	// The creatures that have been hit since the last call, by their ids; each of them once.
	std::vector<uint32_t> TakePulseHits();
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See magic_effects.h.
#include "magic_effects.h"

#include "engine/game_data.h"
#include "engine/pulse_hits.h"

#include <cstring>

namespace
{
	NVSEEventManagerInterface::NativeEventHandler g_handler = nullptr;

	bool SetHandler(const char* event, NVSEEventManagerInterface::NativeEventHandler handler)
	{
		if (_stricmp(event, "onmagiceffecthit"))
			return false;
		g_handler = handler;
		return true;
	}

	void* QueryInterface(UInt32 id)
	{
		static NVSEEventManagerInterface events = {nullptr, nullptr, nullptr, SetHandler, nullptr};
		return id == kInterface_EventManager ? &events : nullptr;
	}
}

made_up_game::MagicEffects::MagicEffects()
{
	pulse.At<uint32_t>(engine::kForm_Id) = engine::kPulseEffects[0];
	otherPulse.At<uint32_t>(engine::kForm_Id) = engine::kPulseEffects[1];
	fire.At<uint32_t>(engine::kForm_Id) = 0x00012345;
	NVSEInterface nvse = {};
	nvse.QueryInterface = QueryInterface;
	engine::FindEvents(nvse);
}

bool made_up_game::MagicEffects::AreHeard()
{
	return g_handler != nullptr;
}

void made_up_game::MagicEffects::Hit(GameObject& actor, GameObject& effect)
{
	void* parameters[] = {&actor, &effect};
	g_handler(nullptr, parameters);
}

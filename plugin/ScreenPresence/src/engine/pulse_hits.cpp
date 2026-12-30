// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See pulse_hits.h. It isn't known on which of its threads the game tells about a hit, so the list has a lock.
#include "pulse_hits.h"

#include "game_data.h"
#include "memory.h"

#include <algorithm>
#include <iterator>
#include <mutex>
#include <utility>

namespace
{
	using namespace engine;

	constexpr char kEvent[] = "OnMagicEffectHit";
	constexpr size_t kMostHits = 64;  // more at once than there are robots

	NVSEEventManagerInterface* s_events = nullptr;
	std::mutex& s_lock = *new std::mutex;  // never destroyed: the game may still tell something while it exits
	std::vector<uint32_t>& s_hits = *new std::vector<uint32_t>;

	bool IsPulse(const void* effect)
	{
		return effect && std::count(std::begin(kPulseEffects), std::end(kPulseEffects), At<uint32_t>(effect, kForm_Id));
	}

	// The id of a creature that a pulse has hit; 0 if it was something else.
	uint32_t WhomPulseHit(const void* target, const void* effect)
	{
		return Guarded(uint32_t{0}, [=]() -> uint32_t {
			const bool isRobot = target && IsPulse(effect) && At<uint8_t>(target, kForm_Type) == kFormType_Creature;
			return isRobot ? At<uint32_t>(target, kForm_Id) : 0;
		});
	}

	// xNVSE calls it for every magic effect that hits somebody: parameters are the target and the effect.
	void HandleEffect(void*, void* parameters)
	{
		void* const* given = static_cast<void* const*>(parameters);
		const uint32_t robot = WhomPulseHit(given[0], given[1]);
		if (!robot)
			return;
		std::lock_guard<std::mutex> lock(s_lock);
		if (s_hits.size() < kMostHits && std::find(s_hits.begin(), s_hits.end(), robot) == s_hits.end())
			s_hits.push_back(robot);
	}
}

void engine::FindEvents(const NVSEInterface& nvse)
{
	s_events = static_cast<NVSEEventManagerInterface*>(nvse.QueryInterface(kInterface_EventManager));
}

bool engine::ListenForPulses()
{
	return s_events && s_events->SetNativeEventHandler(kEvent, HandleEffect);
}

std::vector<uint32_t> engine::TakePulseHits()
{
	std::lock_guard<std::mutex> lock(s_lock);
	return std::exchange(s_hits, {});
}

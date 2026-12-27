// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See crackle_watcher.h.
#include "crackle_watcher.h"

#include "../effects/picture_rolls.h"
#include "../effects/sound_effects.h"
#include "../engine/sounds.h"
#include "../settings/config.h"

#include <algorithm>

CrackleWatcher g_crackleWatcher;

namespace
{
	constexpr int kMostSounds = 16;
	constexpr int kUsualVolume = 100;  // percent

	void Treat(const engine::Voice& sound, double now)
	{
		if (sound_effects::IsOurs(sound.key))
			return;
		if (g_pictureRolls.HidesGameRoll(sound.speaker, now))
			engine::StopSound(sound.key);  // its picture stays still
		else if (g_config.crackleVolume != kUsualVolume)
			sound_effects::SetCrackleVolume(sound.key, g_config.crackleVolume);
	}
}

void CrackleWatcher::Frame(double now)
{
	engine::Voice sounds[kMostSounds];
	const int count = sounds_.Read(sounds, kMostSounds);
	if (count < 0)
		return;
	std::vector<uint32_t> keys;
	for (int i = 0; i < count; ++i)
	{
		const engine::Voice& sound = sounds[i];
		keys.push_back(sound.key);
		const bool isKnown = std::find(known_.begin(), known_.end(), sound.key) != known_.end();
		if (sound.speaker && !isKnown)
			Treat(sound, now);
	}
	known_.swap(keys);
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Plays, silences and turns down single sounds with the game's own functions, so they come from a place in the world,
// are as loud as the game's setting for effects says, and pause with the game. Every function is guarded.
#pragma once

#include <cstdint>

namespace engine
{
	// The game's handle of a sound (BSSoundHandle). It is only a number and can be made anew for any sound that plays.
	struct SoundHandle
	{
		uint32_t id;
		uint32_t looping;
		uint32_t state;
	};
	constexpr uint32_t kNoSound = ~0u;

	constexpr double kSilent = 9600;  // hundredths of a decibel: nothing is left to be heard

	// How loud a sound is at which distance.
	struct Loudness
	{
		double quieter;     // than the file, in hundredths of a decibel; 0 to kSilent
		float fullUntil;    // as loud as it gets up to this distance
		float silentFrom;   // and not to be heard from this one on
	};

	// Plays a file (below Data\Sound) from a reference, and follows it. id: the number of the sound, or kNoSound if
	// the game made none. False if it can't be played.
	bool PlaySoundFrom(void* ref, const char* file, const Loudness& loudness, uint32_t& id);

	// Plays a file (below Data\Sound) from nowhere in particular, also while a menu is open. quieter: than the file, in
	// hundredths of a decibel; 0 to kSilent. id, and what is returned: as above.
	bool PlaySoundInMenu(const char* file, double quieter, uint32_t& id);

	// Stops a sound that plays.
	void StopSound(uint32_t id);

	// Makes a sound that already plays so much quieter than its file, in hundredths of a decibel; 0 to kSilent.
	void SetAttenuation(uint32_t id, double quieter);
}

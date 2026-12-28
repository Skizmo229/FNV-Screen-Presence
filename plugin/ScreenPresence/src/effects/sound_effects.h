// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Sounds from the game's own files that this mod plays from the place of a robot or a big screen: the siren of the
// police and army robots, and the crackle of a glitch. They are as loud as the game's setting for effects says.
//
// The makers of the game meant these robots to chirp at random (once a second a chance of 6 %, within 16 m), but the
// record of that sound (NPCSecuritronSiren, 001567F8) looks in a folder that doesn't exist, so in the game they are
// silent. The files are there, and the mod plays them itself.
#pragma once

#include <cstdint>

namespace sound_effects
{
	// Plays one of the game's eight sirens (1 to 8), two short chirps like those of a police car, from this robot.
	// volume: percent. False if it can't be played.
	bool PlaySiren(void* robot, int siren, int volume);

	// The same without a robot, for the settings menu. One that still plays there stops.
	bool PlaySirenInMenu(int siren, int volume);

	enum class Crackle
	{
		kSoft,       // for a random glitch, or a damaged robot: as loud as the game's own crackles
		kLoud,       // for a hard hit, or when a robot gets another face
		kBigScreen,  // for the glitch that hides a jump in Mr. House's video: he speaks right after it
	};

	// Plays the next of the game's crackles (crackles.h) from this robot or screen, as loud as the setting
	// CrackleVolume says. False if it can't be played.
	bool PlayCrackle(void* from, Crackle crackle);

	// How far away a crackle can be heard.
	float ReachOf(Crackle crackle);

	// Sets how loud a crackle is that the game itself plays. sound: its number (engine/sounds.h); volume: percent.
	void SetCrackleVolume(uint32_t sound, int volume);

	// Whether a sound that plays now is one of those above, and not the game's own.
	bool IsOurs(uint32_t sound);

	// Says that a sound is one of ours. The functions above do so by themselves.
	void MarkAsOurs(uint32_t sound);
}

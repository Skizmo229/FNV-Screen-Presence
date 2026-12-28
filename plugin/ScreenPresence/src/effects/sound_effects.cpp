// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See sound_effects.h. How loud each sound is and how far it carries was chosen by ear. Attenuations are in hundredths
// of a decibel.
#include "sound_effects.h"

#include "../engine/sounds.h"
#include "../settings/config.h"
#include "crackles.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
	constexpr int kSirens = 8;

	// How much quieter than its file each siren is played, so that all are about as loud as the robots' voices.
	constexpr double kSirenAttenuation[kSirens] = {400, 0, 0, 0, 0, 620, 190, 0};
	constexpr float kSirenFullUntil = 500;     // as loud as it gets up to 7 m
	constexpr float kSirenSilentFrom = 5000;   // and not to be heard from 70 m on

	constexpr double kGameCrackle = 1674;  // so much quieter than the files the game plays its own crackles

	constexpr engine::Loudness kSoftCrackle = {kGameCrackle, 245, 1200};
	constexpr engine::Loudness kLoudCrackle = {700, 245, 2500};
	constexpr engine::Loudness kBigScreenCrackle = {1200, 600, 3000};

	// The numbers of the last sounds that were played here. When it is full, the oldest makes room.
	constexpr uint32_t kMostRemembered = 64;
	uint32_t s_ourSounds[kMostRemembered];
	uint32_t s_ourSoundCount = 0;  // since the game was started

	// The attenuation of a sound at so many percent of its usual volume, which has to be more than 0.
	double AtVolume(double attenuation, int volume)
	{
		return attenuation - 2000 * log10(volume / 100.0);
	}

	// The file of a siren. False if there is none with this number.
	bool FindSiren(int siren, char (&file)[100])
	{
		if (siren < 1 || siren > kSirens)
			return false;
		sprintf_s(file, "fx\\npc\\robotsecuritron\\siren\\npc_securitron_siren_%02d.wav", siren);
		return true;
	}

	bool Play(void* from, const char* file, const engine::Loudness& loudness)
	{
		uint32_t sound;
		const bool plays = engine::PlaySoundFrom(from, file, loudness, sound);
		if (sound != engine::kNoSound)
			sound_effects::MarkAsOurs(sound);
		return plays;
	}

	const engine::Loudness& LoudnessOf(sound_effects::Crackle crackle)
	{
		switch (crackle)
		{
		case sound_effects::Crackle::kLoud:
			return kLoudCrackle;
		case sound_effects::Crackle::kBigScreen:
			return kBigScreenCrackle;
		default:
			return kSoftCrackle;
		}
	}
}

bool sound_effects::PlaySiren(void* robot, int siren, int volume)
{
	char file[100];
	if (volume <= 0 || !FindSiren(siren, file))
		return false;
	return Play(robot, file, {AtVolume(kSirenAttenuation[siren - 1], volume), kSirenFullUntil, kSirenSilentFrom});
}

bool sound_effects::PlaySirenInMenu(int siren, int volume)
{
	static uint32_t s_last = engine::kNoSound;
	if (s_last != engine::kNoSound)
		engine::StopSound(s_last);
	s_last = engine::kNoSound;
	char file[100];
	if (volume <= 0 || !FindSiren(siren, file))
		return false;
	const bool plays = engine::PlaySoundInMenu(file, AtVolume(kSirenAttenuation[siren - 1], volume), s_last);
	if (s_last != engine::kNoSound)
		MarkAsOurs(s_last);
	return plays;
}

bool sound_effects::PlayCrackle(void* from, Crackle crackle)
{
	if (g_config.crackleVolume <= 0)
		return false;
	char file[100];
	sprintf_s(file, "fx\\npc\\robotsecuritron\\screenglitch\\npc_securitron_screenglitch_%02d.wav", 1 + NextCrackle());
	engine::Loudness loudness = LoudnessOf(crackle);
	loudness.quieter = AtVolume(loudness.quieter, g_config.crackleVolume);
	return Play(from, file, loudness);
}

float sound_effects::ReachOf(Crackle crackle)
{
	return LoudnessOf(crackle).silentFrom;
}

void sound_effects::SetCrackleVolume(uint32_t sound, int volume)
{
	engine::SetAttenuation(sound, volume > 0 ? AtVolume(kGameCrackle, volume) : engine::kSilent);
}

bool sound_effects::IsOurs(uint32_t sound)
{
	const auto end = s_ourSounds + std::min(s_ourSoundCount, kMostRemembered);
	return std::find(s_ourSounds, end, sound) != end;
}

void sound_effects::MarkAsOurs(uint32_t sound)
{
	s_ourSounds[s_ourSoundCount++ % kMostRemembered] = sound;
}

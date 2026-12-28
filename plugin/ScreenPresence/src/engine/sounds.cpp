// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See sounds.h.
#include "sounds.h"

#include "memory.h"
#include "scene.h"

#include <algorithm>
#include <cstring>

namespace
{
	using namespace engine;

	constexpr float kAboveGround = 90;  // about the height of a robot's screen

	void Attenuate(SoundHandle& sound, double quieter)
	{
		const uint32_t hundredths = static_cast<uint32_t>(std::clamp(quieter, 0.0, kSilent));
		Call<bool>(kFunc_Sound_SetAttenuation, &sound, hundredths);
	}

	// Makes a sound of a file, so much quieter. False if the game doesn't.
	bool Make(SoundHandle& sound, const char* file, uint32_t flags, double quieter)
	{
		char path[MAX_PATH];  // the game may write into it
		strcpy_s(path, file);
		void* manager = reinterpret_cast<void*>(kAddr_AudioManager);
		Call<void*>(kFunc_AudioManager_MakeSound, manager, &sound, path, flags, nullptr);
		if (sound.id == kNoSound)
			return false;
		Attenuate(sound, quieter);
		return true;
	}

	// How it fades between near and far, in five steps: percent, as the game's record for the Securitrons' siren
	// (NPCSecuritronSiren) has them.
	void SetFading(SoundHandle& sound)
	{
		Call<void>(kFunc_Sound_SetFading, &sound, 100u, 38u, 18u, 5u, 0u);
	}

	// Where it comes from: from above the ground at first, then from the 3D of the reference wherever that goes.
	void Attach(SoundHandle& sound, const void* ref, void* root)
	{
		const float* position = &At<float>(ref, kRef_Position);
		Call<bool>(kFunc_Sound_SetPosition, &sound, position[0], position[1], position[2] + kAboveGround);
		Call<void>(kFunc_Sound_Follow, &sound, root);
	}
}

bool engine::PlaySoundFrom(void* ref, const char* file, const Loudness& loudness, uint32_t& id)
{
	id = kNoSound;
	return Guarded(false, [&] {
		void* root = RootOf(ref);
		if (!root)
			return false;
		SoundHandle sound = {kNoSound, 0, 0};
		if (!Make(sound, file, kSoundFlags_InTheWorld, loudness.quieter))
			return false;
		id = sound.id;
		Call<void>(kFunc_Sound_SetReach, &sound, loudness.fullUntil, loudness.silentFrom);
		SetFading(sound);
		Attach(sound, ref, root);
		return Call<bool>(kFunc_Sound_Play, &sound, 0u);
	});
}

bool engine::PlaySoundInMenu(const char* file, double quieter, uint32_t& id)
{
	id = kNoSound;
	return Guarded(false, [&] {
		SoundHandle sound = {kNoSound, 0, 0};
		if (!Make(sound, file, kSoundFlags_InMenus, quieter))
			return false;
		id = sound.id;
		return Call<bool>(kFunc_Sound_Play, &sound, 0u);
	});
}

void engine::StopSound(uint32_t id)
{
	Guarded([id] {
		SoundHandle sound = {id, 0, 0};
		Call<bool>(kFunc_Sound_Stop, &sound);
	});
}

void engine::SetAttenuation(uint32_t id, double quieter)
{
	Guarded([id, quieter] {
		SoundHandle sound = {id, 0, 0};
		Attenuate(sound, quieter);
	});
}

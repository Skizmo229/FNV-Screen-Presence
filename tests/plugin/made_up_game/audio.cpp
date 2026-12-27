// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See audio.h. There is only one audio manager in the game, and so here.
#include "audio.h"

#include "engine/sounds.h"
#include "game_memory.h"
#include "util/clock.h"

#include <windows.h>

#include <algorithm>
#include <cstring>

namespace
{
	constexpr size_t kLongestPath = 254;
	constexpr uint32_t kFirstKey = 100;           // of the game's own sounds
	constexpr uint32_t kFirstRequested = 100000;  // of those that the plugin asks for

	made_up_game::AudioManager* g_audio = nullptr;
	uint32_t g_requestedCount = 0;

	void* TheGames()
	{
		return reinterpret_cast<void*>(engine::kAddr_AudioManager);
	}

	void* TableAt(size_t offset)
	{
		return &engine::At<uint8_t>(TheGames(), offset);
	}

	uint32_t& IdIn(void* handle)
	{
		return static_cast<engine::SoundHandle*>(handle)->id;
	}
}

namespace made_up_game
{
	void PlayingSound::MoveTo(float east, float north, float up)
	{
		float* position = &At<float>(engine::kGameSound_Position);
		position[0] = east;
		position[1] = north;
		position[2] = up;
	}

	AudioManager::AudioManager() :
		playing_(TableAt(engine::kAudio_PlayingSounds)), sources_(TableAt(engine::kAudio_SoundObjects)),
		lastKey_(kFirstKey)
	{
		g_audio = this;
		for (size_t offset : engine::kAudio_Locks)
			InitializeCriticalSection(&engine::At<CRITICAL_SECTION>(TheGames(), offset));
		ReplaceSoundFunctions();
	}

	PlayingSound* AudioManager::Start(const std::string& path, VoiceState state)
	{
		sounds_.push_back(std::make_unique<PlayingSound>());
		PlayingSound* sound = sounds_.back().get();
		sound->key = ++lastKey_;
		sound->SetState(state);
		strcpy_s(&sound->At<char>(engine::kGameSound_Path), kLongestPath, path.c_str());
		playing_.Put(sound->key, sound);
		return sound;
	}

	void AudioManager::End(PlayingSound*& sound)
	{
		if (!sound)
			return;
		playing_.Remove(sound->key);
		sources_.Remove(sound->key);
		const auto isThis = [sound](const std::unique_ptr<PlayingSound>& other) { return other.get() == sound; };
		sounds_.erase(std::find_if(sounds_.begin(), sounds_.end(), isThis));
		sound = nullptr;
	}

	bool AudioManager::IsStopped(const PlayingSound& sound) const
	{
		return std::find(stopped_.begin(), stopped_.end(), sound.key) != stopped_.end();
	}

	int AudioManager::CountCrackles() const
	{
		return static_cast<int>(std::count_if(requested.begin(), requested.end(), [](const RequestedSound& sound) {
			return sound.IsCrackle() && sound.isPlayed;
		}));
	}

	void AudioManager::ReplaceSoundFunctions()
	{
		ReplaceFunction(engine::kFunc_AudioManager_MakeSound, MakeSound);
		ReplaceFunction(engine::kFunc_Sound_SetAttenuation, SetAttenuation);
		ReplaceFunction(engine::kFunc_Sound_SetReach, SetReach);
		ReplaceFunction(engine::kFunc_Sound_SetFading, SetFading);
		ReplaceFunction(engine::kFunc_Sound_SetPosition, SetPosition);
		ReplaceFunction(engine::kFunc_Sound_Follow, Follow);
		ReplaceFunction(engine::kFunc_Sound_Play, Play);
		ReplaceFunction(engine::kFunc_Sound_Stop, Stop);
	}

	// The one to which a handle belongs; null for a sound of the game, and for one that the test has forgotten.
	RequestedSound* AudioManager::Requested(const void* handle)
	{
		const uint32_t id = static_cast<const engine::SoundHandle*>(handle)->id;
		for (RequestedSound& sound : g_audio->requested)
		{
			if (sound.id == id)
				return &sound;
		}
		return nullptr;
	}

	void* __fastcall AudioManager::MakeSound(void* manager, void*, void* handle, char* file, uint32_t flags,
	                                         void* record)
	{
		if (manager != TheGames() || record)
		{
			IdIn(handle) = engine::kNoSound;
			return handle;
		}
		RequestedSound sound;
		sound.id = kFirstRequested + g_requestedCount++;
		sound.file = file;
		sound.flags = flags;
		sound.at = NowSeconds();
		IdIn(handle) = sound.id;
		g_audio->requested.push_back(sound);
		return handle;
	}

	bool __fastcall AudioManager::SetAttenuation(void* handle, void*, uint32_t hundredthsOfDecibel)
	{
		if (RequestedSound* sound = Requested(handle))
			sound->quieterDecibels = hundredthsOfDecibel / 100.0;
		return true;
	}

	void __fastcall AudioManager::SetReach(void* handle, void*, float, float silentFrom)
	{
		if (RequestedSound* sound = Requested(handle))
			sound->reach = silentFrom;
	}

	void __fastcall AudioManager::SetFading(void*, void*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)
	{
	}

	bool __fastcall AudioManager::SetPosition(void* handle, void*, float, float, float up)
	{
		if (RequestedSound* sound = Requested(handle))
			sound->up = up;
		return true;
	}

	void __fastcall AudioManager::Follow(void* handle, void*, void* object)
	{
		if (RequestedSound* sound = Requested(handle))
			sound->source = object;
	}

	bool __fastcall AudioManager::Play(void* handle, void*, uint32_t again)
	{
		RequestedSound* sound = Requested(handle);
		if (sound)
			sound->isPlayed = again == 0;
		return sound && sound->isPlayed;
	}

	bool __fastcall AudioManager::Stop(void* handle)
	{
		g_audio->stopped_.push_back(IdIn(handle));
		return true;
	}

	std::string VoicePath(const std::string& folder, const std::string& name)
	{
		return "Data\\Sound\\Voice\\FalloutNV.esm\\" + folder + "\\" + name + ".ogg";
	}

	std::string CracklePath(int which)
	{
		return "Data\\Sound\\fx\\npc\\robotsecuritron\\screenglitch\\npc_securitron_screenglitch_0" +
		       std::to_string(which) + ".wav";
	}
}

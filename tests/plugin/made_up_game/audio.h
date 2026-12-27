// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The game's audio manager, in both directions: the sounds that the game plays, such as voices that come and go, and
// those that the plugin has it play. Nothing can be heard: what is asked for is written down.
#pragma once

#include "game_object.h"
#include "hash_table.h"

#include <memory>
#include <string>
#include <vector>

namespace made_up_game
{
	// The state of a voice, as it was seen in the game.
	enum class VoiceState : uint32_t
	{
		kListed = 0x901,   // it is being prepared, and can't be heard yet
		kHeard = 0x2921,
		kPaused = 0x2941   // while the pause menu is open
	};

	// A sound that the game plays.
	struct PlayingSound : GameObject
	{
		uint32_t key = 0;  // its number: another one each time

		void SetState(VoiceState state) { At<VoiceState>(engine::kGameSound_State) = state; }
		void MoveTo(float east, float north, float up);
	};

	// A sound that the plugin has asked for.
	struct RequestedSound
	{
		uint32_t id = 0;
		std::string file;              // below Data\Sound
		uint32_t flags = 0;
		double quieterDecibels = 0;    // than the file
		float reach = 0;               // it can't be heard any more from here on
		float up = 0;                  // how far above the ground it is
		const void* source = nullptr;  // the 3D that it follows
		double at = 0;                 // when: in seconds of the made-up time
		bool isPlayed = false;         // once, not again and again

		bool IsCrackle() const { return file.find("\\screenglitch\\") != std::string::npos; }
	};

	class AudioManager
	{
	public:
		AudioManager();

		// The game begins to play a file, given with its path from the game's folder on.
		PlayingSound* Start(const std::string& path, VoiceState state);

		// It ends; the pointer is null after that. Null is allowed.
		void End(PlayingSound*& sound);

		// The sound comes from this object (a part of the 3D of whoever speaks).
		void SetSource(const PlayingSound& sound, NiObject& object) { sources_.Put(sound.key, &object); }

		// Whether the plugin has stopped this sound of the game.
		bool IsStopped(const PlayingSound& sound) const;

		// What the plugin has asked for, in this order. A test may clear it.
		std::vector<RequestedSound> requested;

		// How many crackles of a screen it has played among those.
		int CountCrackles() const;

	private:
		// These stand in for the game's functions that make and change a sound.
		static void ReplaceSoundFunctions();
		static RequestedSound* Requested(const void* handle);
		static void* __fastcall MakeSound(void* manager, void*, void* handle, char* file, uint32_t flags, void* record);
		static bool __fastcall SetAttenuation(void* handle, void*, uint32_t hundredthsOfDecibel);
		static void __fastcall SetReach(void* handle, void*, float fullUntil, float silentFrom);
		static void __fastcall SetFading(void*, void*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
		static bool __fastcall SetPosition(void* handle, void*, float east, float north, float up);
		static void __fastcall Follow(void* handle, void*, void* object);
		static bool __fastcall Play(void* handle, void*, uint32_t again);
		static bool __fastcall Stop(void* handle);

		HashTable playing_;
		HashTable sources_;
		std::vector<std::unique_ptr<PlayingSound>> sounds_;
		std::vector<uint32_t> stopped_;
		uint32_t lastKey_;
	};

	// The path of a voice. folder: that of the speaker's voice type.
	std::string VoicePath(const std::string& folder, const std::string& name);

	// The path of one of the game's crackles, 1 to 5.
	std::string CracklePath(int which);
}

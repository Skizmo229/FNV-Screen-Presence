// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See voices.h. The locks are given back after the guarded part, so that they are free again even if the list was
// broken.
#include "voices.h"

#include "hash_map.h"
#include "memory.h"
#include "references.h"

#include <cstring>
#include <iterator>

namespace
{
	using namespace engine;

	constexpr int kLocks = static_cast<int>(std::size(kAudio_Locks));
	constexpr int kLongestPath = 254;

	// In case a list has no end, or is no list: so many entries are looked at.
	constexpr uint32_t kMostBuckets = 65536;
	constexpr int kMostSounds = 20000;
	constexpr int kMostObjectsInBucket = 2000;

	// The path of a sound in lower case and with backslashes only, and where in it the name of the file is.
	struct SoundPath
	{
		char text[kLongestPath + 2];
		int nameBegin;
		int nameEnd;  // without the extension
	};

	void ReadPath(const char* original, SoundPath& path)
	{
		int length = 0;
		int dot = -1;
		path.nameBegin = 0;
		for (; length < kLongestPath && original[length]; ++length)
		{
			char letter = original[length];
			if (letter >= 'A' && letter <= 'Z')
				letter += 'a' - 'A';
			else if (letter == '/')
				letter = '\\';
			path.text[length] = letter;
			if (letter == '\\')
			{
				path.nameBegin = length + 1;
				dot = -1;
			}
			else if (letter == '.')
				dot = length;
		}
		path.text[length] = 0;
		path.nameEnd = dot < 0 ? length : dot;
	}

	// The id of the reference from which a sound comes; 0 if that isn't known.
	uint32_t SpeakerOf(const void* audioManager, uint32_t key)
	{
		return Guarded(0u, [=] {
			const void* objects = &At<uint8_t>(audioManager, kAudio_SoundObjects);
			if (BucketCount(objects) > kMostBuckets)
				return 0u;
			return IdOf(OwnerOf(FindInMap(objects, key, kMostObjectsInBucket)));
		});
	}

	// Fills in a voice from a sound of the game. False if it isn't from that folder.
	bool ReadVoice(const void* audioManager, const MapEntry& entry, const char* folder, Voice& voice)
	{
		const void* sound = entry.value;
		SoundPath path;
		ReadPath(&At<char>(sound, kGameSound_Path), path);
		const int length = path.nameEnd - path.nameBegin;
		if (!strstr(path.text, folder) || length <= 0 || length >= static_cast<int>(sizeof(voice.name)))
			return false;
		memcpy(voice.name, path.text + path.nameBegin, length);
		voice.name[length] = 0;
		voice.key = entry.key;
		voice.state = At<uint32_t>(sound, kGameSound_State);
		voice.speaker = SpeakerOf(audioManager, entry.key);
		memcpy(voice.position, &At<float>(sound, kGameSound_Position), sizeof(voice.position));
		return true;
	}

	// Goes through the list of sounds. Returns how many voices were found.
	int ReadList(const void* audioManager, const char* folder, Voice* voices, int most)
	{
		const void* sounds = &At<uint8_t>(audioManager, kAudio_PlayingSounds);
		const uint32_t bucketCount = BucketCount(sounds);
		MapEntry** buckets = Buckets(sounds);
		int count = 0;
		int seen = 0;
		for (uint32_t i = 0; buckets && i < bucketCount && i < kMostBuckets; ++i)
		{
			for (const MapEntry* entry = buckets[i]; entry && seen < kMostSounds && count < most; entry = entry->next)
			{
				++seen;
				if (entry->value && ReadVoice(audioManager, *entry, folder, voices[count]))
					++count;
			}
		}
		return count;
	}

	CRITICAL_SECTION* LockOf(void* audioManager, int which)
	{
		return &At<CRITICAL_SECTION>(audioManager, kAudio_Locks[which]);
	}

	// Takes the locks, one after the other, until one isn't free. Returns how many it has got.
	int TakeLocks(void* audioManager)
	{
		int held = 0;
		Guarded([&] {
			while (held < kLocks && TryEnterCriticalSection(LockOf(audioManager, held)))
				++held;
		});
		return held;
	}
}

bool engine::Voice::IsHeard() const
{
	return (state & kGameSoundFlag_Playing) != 0;
}

int engine::ReadVoices(void* audioManager, const char* folder, Voice* voices, int most, bool lock)
{
	int held = lock ? TakeLocks(audioManager) : 0;
	int count = -1;
	if (!lock || held == kLocks)
		count = Guarded(-1, [=] { return ReadList(audioManager, folder, voices, most); });
	while (held > 0)
		LeaveCriticalSection(LockOf(audioManager, --held));
	return count;
}

int engine::VoiceReader::Read(Voice* voices, int most)
{
	const int count = ReadVoices(reinterpret_cast<void*>(kAddr_AudioManager), folder_, voices, most, usesLocks_);
	failedReads_ = count < 0 ? failedReads_ + 1 : 0;
	if (failedReads_ >= kPatience)
		usesLocks_ = false;
	return count;
}

void engine::VoiceReader::Reset()
{
	failedReads_ = 0;
	usesLocks_ = true;
}

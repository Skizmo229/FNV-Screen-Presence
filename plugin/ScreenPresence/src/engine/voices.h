// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Which voices the game is playing: the faces and the videos follow them. The clips and the lines of the faces have the
// names of the voice files, so the path of a sound says what belongs to it.
//
// Another thread of the game changes the list of sounds while it is read here. So every lock of the audio manager is
// taken first, but never waited for: that can neither stall nor deadlock the game. If one isn't free, nothing is known
// in this frame, and the next one tries again. Everything here is guarded.
#pragma once

#include <cstdint>

namespace engine
{
	// A voice, or any other sound from the folder that is asked for.
	struct Voice
	{
		uint32_t key;       // the number of the sound: another one each time a file is played
		uint32_t state;     // the game's flags, for the log
		char name[80];      // of the file, in lower case, without its folder and extension
		uint32_t speaker;   // the id of the reference it comes from; 0 = unknown
		float position[3];  // where it is in the world

		// Whether it can be heard now. The game lists a voice a moment before that, and also while it is paused.
		bool IsHeard() const;
	};

	// Lists the sounds of the audio manager that come from this folder: a part of their path, in lower case, with
	// backslashes around it. Returns how many there are, at most so many; -1 if the list can't be read now. lock =
	// false reads it without the locks, as JIP LN NVSE does.
	int ReadVoices(void* audioManager, const char* folder, Voice* voices, int most, bool lock = true);

	// Reads the voices of one folder, once per frame.
	class VoiceReader
	{
	public:
		// So many frames in a row the locks may be taken; after that the list is read without them.
		static constexpr int kPatience = 300;

		// folder: see ReadVoices. Has to stay as long as this object.
		explicit VoiceReader(const char* folder) : folder_(folder) {}

		// Like ReadVoices.
		int Read(Voice* voices, int most);

		// Is patient again, and uses the locks.
		void Reset();

		bool UsesLocks() const { return usesLocks_; }

		// In so many frames in a row the list couldn't be read.
		int FailedReads() const { return failedReads_; }

	private:
		const char* folder_;
		int failedReads_ = 0;
		bool usesLocks_ = true;
	};
}

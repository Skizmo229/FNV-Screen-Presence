// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Keeps the player of the videos (video/clip_player.h) in step with a conversation of the game. It looks at the voices
// that the game has listed, frame by frame, and tells the player when a line is about to come, when its voice starts,
// when it was cut off, and when the conversation is over. house_screen.h and video_screen.h own one each.
#pragma once

#include "../engine/voice_clock.h"
#include "../engine/voices.h"
#include "../util/log.h"
#include "../video/clip_player.h"
#include "../video/media_time.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// What there is of a conversation in one frame.
struct DialogueState
{
	// So many voices are looked at: more than are ever listed for one screen.
	static constexpr int kMostVoices = 8;

	const engine::Voice* voices = nullptr;  // those that belong to this screen, as a VoiceReader has found them
	int voiceCount = 0;             // negative = the game's list couldn't be read; then nothing happens in this frame
	bool menuOpen = false;          // the player is in a conversation
	bool screenIsHere = false;      // the player is where the screen is, and it is on
	bool gamePaused = false;
};

class DialogueFollower
{
public:
	// takeScreen: asks whether the screen can show a video now, and makes it ready for that. Asked only when there is
	// one to show. The player has to live as long as this object.
	DialogueFollower(ClipPlayer& player, std::function<bool()> takeScreen);

	// Once per frame, with a time from TimeAt().
	void Update(MediaTime now, const DialogueState& state);

	// The time for Update() and for the player. It stands still while a voice is paused, so that the video stays in
	// step with it. now: the real time. Once per frame, or more often.
	MediaTime TimeAt(MediaTime now) { return clock_.At(now); }

	// For the tests: whether a conversation is going on that is shown on this screen.
	bool Engaged() const { return engaged_; }

	// Forgets the conversation.
	void Reset();

private:
	// The voice that he follows.
	struct Line
	{
		uint32_t key = 0;        // of the voice in the game's list
		uint32_t state = 0;      // its flags there, for the log
		bool isHeard = false;    // now; not before it begins, and not while it is paused
		std::wstring clip;
		bool hasClip = false;
		bool started = false;    // it can be heard, or is taken to be
		bool seenPlaying = false;
		MediaTime listedAt = 0;
		MediaTime startedAt = 0;
		MediaTime goneAt = 0;    // when it was no longer in the list; 0 = it is still there
		bool cutOff = false;     // it ended before its time, and he hasn't been told to rest yet
	};

	const engine::Voice* FindNewVoice(const DialogueState& state) const;
	const engine::Voice* FindFollowedVoice(const DialogueState& state) const;
	void BeginLine(const engine::Voice& voice, MediaTime now);
	void WatchLine(const engine::Voice& voice, bool gamePaused, MediaTime now);
	void EndLine(MediaTime now);
	void VoiceStarts(MediaTime now);
	void EndConversationIfQuiet(const DialogueState& state, MediaTime now);
	void WaitOnEmptyScreen(MediaTime now);

	ClipPlayer& player_;
	std::function<bool()> takeScreen_;
	engine::VoiceClock clock_;
	bool engaged_ = false;
	std::optional<Line> line_;
	std::vector<uint32_t> knownKeys_;  // of the voices in the last frame
	MediaTime busyAt_ = 0;             // when there was a voice or an open menu last
	MediaTime nextLookAt_ = 0;         // when to ask again whether an empty screen can show him waiting
};

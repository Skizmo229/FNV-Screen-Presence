// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See dialogue_follower.h. The game lists a voice 0.3 to 1 s before it can be heard, and sets a bit when it starts.
#include "dialogue_follower.h"

#include "../util/log.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace
{
	// After a line is cut off, so long he waits for the next one: usually it comes at once.
	constexpr MediaTime kNextLineComesWithin = FromMilliseconds(200);

	// No voice and no open menu for this long: the conversation is over.
	constexpr MediaTime kConversationOver = FromMilliseconds(3000);

	// A voice that has been listed this long without starting is taken to be heard.
	constexpr MediaTime kSurelyStarted = FromMilliseconds(3000);

	// A line that ends at most this long before its voice does was not cut off.
	constexpr double kNearlyFinishedSeconds = 0.3;

	constexpr MediaTime kBetweenLooks = FromMilliseconds(500);
}

DialogueFollower::DialogueFollower(ClipPlayer& player, std::function<bool()> takeScreen) :
	player_(player), takeScreen_(std::move(takeScreen))
{
}

void DialogueFollower::Reset()
{
	engaged_ = false;
	line_.reset();
	knownKeys_.clear();
	clock_.Stop(false);
}

void DialogueFollower::Update(MediaTime now, const DialogueState& state)
{
	if (state.voiceCount < 0)
		return;
	const engine::Voice* const newVoice = FindNewVoice(state);
	const engine::Voice* const followed = FindFollowedVoice(state);
	knownKeys_.clear();
	for (int i = 0; i < state.voiceCount; ++i)
		knownKeys_.push_back(state.voices[i].key);

	if (newVoice)
		BeginLine(*newVoice, now);
	else if (followed)
		WatchLine(*followed, state.gamePaused, now);
	else if (line_)
		EndLine(now);
	EndConversationIfQuiet(state, now);
	if (state.screenIsHere && !player_.Active())
		WaitOnEmptyScreen(now);
}

// The last one in the list that wasn't there in the frame before; null if there is none.
const engine::Voice* DialogueFollower::FindNewVoice(const DialogueState& state) const
{
	const engine::Voice* found = nullptr;
	for (int i = 0; i < state.voiceCount; ++i)
		if (std::find(knownKeys_.begin(), knownKeys_.end(), state.voices[i].key) == knownKeys_.end())
			found = &state.voices[i];
	return found;
}

const engine::Voice* DialogueFollower::FindFollowedVoice(const DialogueState& state) const
{
	for (int i = 0; line_ && i < state.voiceCount; ++i)
		if (state.voices[i].key == line_->key)
			return &state.voices[i];
	return nullptr;
}

// The game has listed another voice: he gets ready for it.
void DialogueFollower::BeginLine(const engine::Voice& voice, MediaTime now)
{
	Log("voice: %s listed (state %X)", voice.name, voice.state);
	line_.reset();
	clock_.Stop(false);
	if (!takeScreen_())
		return;
	engaged_ = true;
	Line& line = line_.emplace();
	line.key = voice.key;
	line.state = voice.state;
	line.isHeard = voice.IsHeard();
	line.clip.assign(voice.name, voice.name + strlen(voice.name));
	line.listedAt = now;
	line.hasClip = player_.Library().Has(line.clip);
	line.seenPlaying = line.isHeard;
	if (!line.hasClip)
	{
		Log("voice: no video for it yet");
		player_.Settle(now);  // better alive and silent than the wrong lips
	}
	else if (!line.isHeard)
		player_.Cue(line.clip, now);
	if (line.isHeard)
		VoiceStarts(now);
}

// The voice is still in the list: sees when it starts, and when it is paused.
void DialogueFollower::WatchLine(const engine::Voice& voice, bool gamePaused, MediaTime now)
{
	Line& line = *line_;
	line.state = voice.state;
	line.isHeard = voice.IsHeard();
	if (!line.started && !line.isHeard && gamePaused)  // then it may be listed for as long as it likes
		line.listedAt = now;
	if (line.isHeard && !line.seenPlaying)
	{
		line.seenPlaying = true;
		VoiceStarts(now);
	}
	else if (!line.started && now - line.listedAt >= kSurelyStarted)
		VoiceStarts(now);
	if (clock_.Stop(line.seenPlaying && !line.isHeard))
		Log("voice: goes on after a pause of %.2f s", clock_.LastPauseSeconds());
}

// It can be heard from now on.
void DialogueFollower::VoiceStarts(MediaTime now)
{
	line_->started = true;
	line_->startedAt = now;
	Log("voice: heard %.0f ms after it was listed (state %X)", ToMilliseconds(now - line_->listedAt), line_->state);
	if (line_->hasClip)
		player_.StartLine(line_->clip, now);
}

// The voice is gone from the list. If it was cut off, he rests, unless the next line follows at once.
void DialogueFollower::EndLine(MediaTime now)
{
	Line& line = *line_;
	clock_.Stop(false);
	if (!line.goneAt)
	{
		line.goneAt = now;
		const double length = player_.Library().VoiceSeconds(line.clip);
		const double played = line.started ? ToSeconds(now - line.startedAt) : 0;
		line.cutOff = !line.started || (length > 0 && played < length - kNearlyFinishedSeconds);
		Log("voice: ended after %.2f s of %.2f%s", played, length, line.cutOff ? ", cut off" : "");
		if (line.cutOff)
			player_.BreakOff(now);
	}
	if (line.cutOff && now - line.goneAt >= kNextLineComesWithin)
	{
		line.cutOff = false;
		player_.Settle(now);
	}
}

void DialogueFollower::EndConversationIfQuiet(const DialogueState& state, MediaTime now)
{
	if (state.voiceCount > 0 || state.menuOpen)
	{
		busyAt_ = now;
		return;
	}
	if (!engaged_ || now - busyAt_ < kConversationOver)
		return;
	Log("voice: conversation over");
	engaged_ = false;
	line_.reset();
	if (!state.screenIsHere || !player_.Idle())
		player_.Hold();
}

// Nothing is on his screen yet: he waits there, alive, until someone talks to him.
void DialogueFollower::WaitOnEmptyScreen(MediaTime now)
{
	if (now < nextLookAt_)
		return;
	nextLookAt_ = now + kBetweenLooks;
	if (takeScreen_())
		player_.Idle();
}

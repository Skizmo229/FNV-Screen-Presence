// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Finds out when a face has something to say. It gets the voices that the game is playing, finds the lines of this face
// among them by the names of their files, and keeps the acting in step with them, also when the game is paused in the
// middle of a line. Other people use the same voice folders too: only the lines in the face file belong to this face.
#pragma once

#include "../engine/voice_clock.h"
#include "../engine/voices.h"

#include <cstdint>
#include <vector>

namespace face
{
class FaceActing;
struct FaceFile;
struct SpokenLine;

// The voices of the game in one frame (engine/voices.h).
struct VoicesNow
{
	const engine::Voice* voices;
	int count;          // negative: the game's list couldn't be read this time
	bool isGamePaused;  // then a voice may be listed for as long as it likes before it can be heard
};

class LineListener
{
public:
	// Forgets what it heard: the face begins anew.
	void Reset();

	// He talks, or is about to.
	bool IsBusy() const { return line_ != nullptr; }

	// The time for this face in seconds: it stands still while his voice is paused. To be asked once in every frame,
	// with the real time in 1/10,000,000 seconds; the acting and Update get what it returns.
	double FaceTime(long long realTime) { return clock_.At(realTime) / 1e7; }

	// Once in every frame: lets him say a line that has begun, or cuts him off. who: what he is called in the log.
	void Update(FaceActing& acting, const FaceFile& face, double now, const VoicesNow& heard, const char* who);

private:
	const engine::Voice* FindMine(const FaceFile& face, double now, const VoicesNow& heard, const char* who);
	bool IsKnown(uint32_t key) const;
	void EndLine(FaceActing& acting, double now, const char* who);

	engine::VoiceClock clock_;
	const SpokenLine* line_ = nullptr;
	uint32_t key_ = 0;                 // which of the game's sounds is his voice
	bool isHeard_ = false;             // he acts to it
	bool isPlaying_ = false;           // the game says that it can be heard
	double listedAt_ = 0;
	double startedAt_ = 0;
	std::vector<uint32_t> knownKeys_;  // the voices of the last frame: a line begins only once
};
}

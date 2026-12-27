// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// A short glitch that hides a hard cut from one of Mr. House's videos to another: when he is interrupted, or a line is
// skipped, and there is no time to move him. clip_player.cpp begins it and says when the cut is done; the glitch grows
// until then and calms down afterwards. There are three kinds, and each comes once before one comes again.
#pragma once

#include "../util/random.h"
#include "../util/shuffle_bag.h"
#include "media_time.h"
#include "pixels.h"
#include "player_tuning.h"
#include "torn_picture.h"

#include <functional>

class JumpGlitch
{
public:
	// onSound: called when one begins, for its sound, but at most every half second. May be empty. Both have to live as
	// long as this object.
	JumpGlitch(const PlayerTuning& tuning, const std::function<void()>& onSound) : tuning_(tuning), onSound_(onSound) {}

	// Begins one. If one is going on, it grows from where that is.
	void Begin(MediaTime now);

	// The picture behind it has changed. voiceAt: when he speaks, 0 = he doesn't; the glitch lasts about until then.
	void CutDone(MediaTime now, MediaTime voiceAt);

	// Ends it at once.
	void Stop();

	bool Running() const { return beganAt_ != 0; }

	// Whether it still waits for the cut.
	bool AwaitsCut() const { return Running() && !cutAt_; }

	// Whether it has grown enough to hide a cut.
	bool HidesCut(MediaTime now) const;

	// Draws it over the clean picture, about 30 times a second, and ends it when its time is over. changed: whether the
	// clean picture is new. Returns whether what is to be seen has changed.
	bool Draw(MediaTime now, const PixelBuffer& clean, int width, int height, bool changed);

	// What Draw() has made.
	const PixelBuffer& Picture() const { return torn_; }

	// Which kind the last one was.
	TornPicture::Kind Kind() const { return kind_; }

private:
	float Strength(MediaTime now) const;
	float RolledSoFar(MediaTime now);

	const PlayerTuning& tuning_;
	const std::function<void()>& onSound_;
	MediaTime beganAt_ = 0;     // 0 = there is none
	MediaTime cutAt_ = 0;       // when the picture changed behind it; 0 = not yet
	MediaTime fallLength_ = 0;  // from then on, so long it calms down
	MediaTime drawnAt_ = 0;
	MediaTime heardAt_ = 0;     // when the last one had a sound
	float firstStrength_ = 0;   // how strong it was when it began, because one was still going on
	float rolledAtCut_ = 0;
	TornPicture::Kind kind_ = TornPicture::kSlips;
	ShuffleBag kinds_;
	TornPicture drawing_;
	PixelBuffer torn_;
};

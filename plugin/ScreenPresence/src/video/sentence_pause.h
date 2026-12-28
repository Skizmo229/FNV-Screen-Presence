// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What Mr. House does between two sentences of a speech. In the videos he pauses for a quarter of a second there, and
// in it he often begins the movement that goes with the next word. In the game about a second passes. If he stopped at
// the end of the clip, he would freeze in the middle of that movement and then be torn out of it.
//
// So the end of the clip is played slower: after his last word he slows down, until he nearly rests at a quiet moment
// (_pause.txt, see clip_library.h), and before the next word he speeds up again. When that is heard, he is where the
// next clip begins, and as fast as it. In between he stands still for a moment, as people do. clip_player.h asks for
// the moment of the clip that belongs to a time.
//
// Nothing else is done to his face here. A breath that raised his whole head, and a head that set off for the next word
// before the clip did, both looked wrong, above all at his eyes.
#pragma once

#include "media_time.h"

class SentencePause
{
public:
	// The clip of a line that began at that time. Its voice is over after voiceLength, he may rest at restsAt, and the
	// clip ends after clipLength; all three counted from its beginning.
	void Plan(MediaTime began, MediaTime voiceLength, MediaTime restsAt, MediaTime clipLength);
	void Clear() { *this = SentencePause(); }

	// Whether there is a plan. Without one, a clip is played as it is.
	bool Planned() const { return planned_; }

	// The voice of the next line will be heard then.
	void Announce(MediaTime now, MediaTime voiceAt);

	// Which moment of the clip is to be seen.
	MediaTime MomentAt(MediaTime now) const;

	// Whether he has come so near to the end of the clip that the next one can follow without a jump.
	bool NearlyOver(MediaTime now) const;

private:
	bool planned_ = false;
	MediaTime began_ = 0;
	MediaTime slowsAt_ = 0;      // a time, as the ones below
	MediaTime speedsUpFrom_ = 0; // 0 = the next voice isn't announced yet
	MediaTime voiceAt_ = 0;
	double slowWay_ = 0;         // so many seconds of the clip pass while he slows down, at most,
	double restsAt_ = 0;         // until this second of it,
	double fastWay_ = 0;         // and so many while he speeds up again
};

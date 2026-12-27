// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Moves Mr. House from the picture that is on the screen into the next clip, while that already plays: which part of
// the way he has come at each moment, and how long all of it takes. face_morph.h draws the pictures. clip_player.h
// joins it to the clips.
#pragma once

#include "face_morph.h"
#include "media_time.h"
#include "pixels.h"
#include "player_tuning.h"

// How he gets into a clip.
struct Arrival
{
	// When the clip's own pictures begin to be seen through those before it.
	enum class Look
	{
		kWithMovement,  // as much as he has moved
		kSoon,          // quickly: he has just been talking, and his mouth has to close right after the last word
		kAtVoice,       // when the voice starts: the clip begins with his eyes shut, as if he were asleep
	};

	int blendMs = 0;        // how long he moves, at least; 0 = the clip goes on where the last one ends, or it is a cut
	bool calm = false;      // he comes to rest: how long that takes depends on how far he has to go
	Look look = Look::kWithMovement;
	MediaTime voiceAt = 0;  // when the voice of this clip will start, or has started; 0 = not known, or it has none

	// The voice has started at that time, sooner than expected.
	void HurryTo(MediaTime voiceStart);
};

class ClipChange
{
public:
	explicit ClipChange(const PlayerTuning& tuning) : tuning_(tuning) {}

	// The next picture that Update() gets belongs to another clip: he moves into it, for at least that long. 0 = no
	// movement.
	void Expect(int blendMs) { expectedMs_ = blendMs; }

	// Begins to move from one picture to another of the same size.
	void Begin(const PixelBuffer& from, const PixelBuffer& to, int width, int height, int blendMs);

	// Once per frame. arrival: how he gets into the clip that plays. newest: the newest picture of that clip, to be
	// kept until the next one comes; fresh: this is the first time it is given. Puts what is to be seen into shown, and
	// returns whether that has changed. Without a change going on, the two buffers simply swap their contents.
	bool Update(MediaTime now, const Arrival& arrival, bool fresh, int width, int height, PixelBuffer& newest,
	            PixelBuffer& shown);

	// The voice has started sooner than expected while he is on his way: he hurries, from where he is.
	void Hurry(MediaTime voiceStart, Arrival& arrival);

	// He stays where he is. Abandon() returns at once, Stop() waits for the threads.
	void Abandon() { running_ = false; }
	void Stop();

	bool Running() const { return running_; }

	// Whether he is moving already; before that, it is worked out how.
	bool OnTheWay() const { return running_ && beganAt_; }

	// Whether the threads are at work.
	bool Busy() const { return morph_.Busy(); }

	// For the tests: whether a change is going on or expected, and how much of the new clip is seen, 0 to 1.
	bool Pending() const { return running_ || expectedMs_; }
	float ShareSeen() const { return expectedMs_ ? 0 : running_ ? asked_.share : 1; }

private:
	// How far he is.
	struct Progress
	{
		float way = 0;    // of the movement, 0 to 1
		float share = 0;  // how much of the new picture is seen, 0 to 1
	};

	void SetOff(MediaTime now, const Arrival& arrival);
	MediaTime CalmLength(float meanPixels);
	Progress ProgressAt(MediaTime now, const Arrival& arrival) const;
	float ShareAt(MediaTime now, const Arrival& arrival, float way) const;
	bool IsWorthDrawing(const Progress& progress) const;

	const PlayerTuning& tuning_;
	FaceMorph morph_;
	int expectedMs_ = 0;
	bool running_ = false;
	MediaTime beganAt_ = 0;  // 0 = he hasn't set off yet
	MediaTime length_ = 0;
	MediaTime endAt_ = 0;
	float cameFrom_ = 0;     // the part of the way that lay behind him at beganAt_
	bool calm_ = false;      // he comes to rest,
	double hesitation_ = 0;  // and hesitates at first; the more, the further it is
	Progress asked_;         // for which the last picture was ordered
};

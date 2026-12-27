// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What a face does while it says nothing: it keeps the look of its last line for a moment, follows the player with its
// eyes, blinks, glances somewhere else now and then, and has passing moods. A suspicious one narrows its eyes and looks
// around. Muggy dreams for some seconds in between.
//
// What he looks like then is in manners.h; here is when he does it.
#pragma once

#include "../../util/random.h"
#include "../manners.h"
#include "../pose.h"
#include "gaze.h"

namespace face
{
// After how many seconds he does something for the first time.
struct FirstTimes
{
	Range blink;
	Range glance;
	Range mood;
};
constexpr FirstTimes kAfterLine = {{0.3, 2.5}, {3, 7}, {5, 12}};
constexpr FirstTimes kAfterCutOff = {{0.3, 2}, {3, 7}, {5, 12}};
constexpr FirstTimes kAfterArrival = {{1, 4}, {2, 7}, {4, 10}};  // the player has just come into sight

// What matters to him in this moment.
struct WaitingMoment
{
	double time;
	const Manners& manners;
	bool isRed;           // he is in a fight
	bool isSuspicious;
	const Gaze& gaze;
	const Expression& last;  // as he looked in the drawing before
	FollowingEyes& eyes;
};

class WaitingFace
{
public:
	// Plans his next blink, glance and mood, counted from that time on.
	void Plan(double from, const FirstTimes& times);

	// He begins to talk: a blink isn't finished.
	void StopBlinking() { blinkStep_ = kNoBlink; }

	// A passing mood ends at once.
	void EndMood() { moodEnd_ = 0; }

	// His line is over: for a moment he looks as he did at its end. last: as he looks now.
	void KeepLook(double time, const Expression& last, const Manners& manners);

	// How he looks in the next drawing. The brows are where they should be; they get there in steps (FaceActing).
	Expression Next(const WaitingMoment& now);

private:
	static constexpr int kNoBlink = -1;

	void TakeTurnsDreaming(const WaitingMoment& now);
	void PlanGlance(const WaitingMoment& now);
	void PlanMood(const WaitingMoment& now);
	void LookAround(const WaitingMoment& now);
	Eyes DirectEyes(Eyes eyes, const WaitingMoment& now) const;
	void Blink(const WaitingMoment& now, bool isDreaming, Expression& expression);

	int blinkStep_ = kNoBlink;  // 0: half shut, 1: shut, 2: half shut
	double blinkAt_ = 0;
	double mouthShutUntil_ = 0;  // a wide one, because he blinks

	Eyes glance_ = kEyesLeft;
	double glanceAt_ = 0;
	double glanceEnd_ = 0;

	Expression mood_;
	double moodAt_ = 0;
	double moodEnd_ = 0;

	Scan scan_;
	double scanAt_ = 0;

	bool isDreaming_ = false;
	double dreamTurnAt_ = 0;  // when he begins or stops to dream
};
}

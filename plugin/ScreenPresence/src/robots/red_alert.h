// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The red screen of a robot in a fight: whether it is called for (RedAlert, for every robot), and how the robots of a
// group turn red one after the other, and grey again (ColourTurn). A face that is drawn live does the tearing by itself
// (faces/acting/screen_state.h).
#pragma once

#include "../engine/actors.h"
#include "robot_limits.h"

// Whether the screen of a robot is to be red: while it fights, and until the fight has been over for a moment, so that
// the colour doesn't go to and fro. One that dies in a fight stays as it was.
class RedAlert
{
public:
	// What the robot does now, and whether its screen is red. Returns whether it is to be red; never, if the settings
	// say so.
	bool IsCalledFor(engine::ActorState state, bool isRed, double now);

private:
	double foughtAt_ = kLongAgo;
};

// What the log says when a screen has changed its colour. isNew: the robot has only just come into sight.
const char* ColourNews(bool isRed, bool isNew);

// Turns the picture of one robot of a group red, or grey again.
class ColourTurn
{
public:
	// Which colour it is to have. When several robots are drawn into a fight at once, they turn one after the other
	// within half a second. lastBeat: how long the last robot of the group waited; it is moved on when this one's turn
	// is planned. isNew: it has only just come into sight; it turns at once, and without tearing. isRedReady: the red
	// drawings can be shown. True when it has turned just now.
	bool Follow(bool toRed, bool isNew, bool isRedReady, double now, double& lastBeat);

	// One step on, every face::kStepSeconds. isLive: its picture is drawn live, and tears there.
	void Step(bool isLive, bool isRedReady, double now);

	bool IsRed() const { return isRed_; }

	// Whether the red drawings are needed: also to turn grey, and before it turns red.
	bool NeedsRed() const { return isRed_ || IsTearing(); }

	// Whether one of the red drawings is to be shown, if they are ready.
	bool ShowsRed() const { return NeedsRed() && !(IsTearing() && stepsToWait_ > 0); }

	// The picture is torn, on its way from one colour to the other.
	bool IsTearing() const { return tearStep_ != kNotTearing; }

	// How far the red has got in the torn picture: 0 to face::kTearSteps - 1.
	int TearStep() const;

	// Planned to turn soon: then it has to be looked at more often.
	bool IsPlanned() const { return turnsAt_ != 0; }

private:
	static constexpr int kNotTearing = -1;

	bool isRed_ = false;
	double turnsAt_ = 0;       // 0: nothing is planned
	double beat_ = 0;          // so long after the first of them
	int tearStep_ = kNotTearing;
	double tearBegan_ = 0;
	int stepsToWait_ = 0;      // before it tears, counted from when the red drawings are ready
};

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What a robot does that isn't drawn live: it blinks, looks at the player or around, winces when it is hit, and its
// picture slips. All it can do is choose among the finished drawings (group_drawings.h), each robot in its own time,
// 12.5 times a second as in a cartoon. FaceActing (faces/acting/) is the same for a face that is drawn live.
#pragma once

#include "../faces/acting/gaze.h"
#include "group_drawings.h"

// What goes on around the robot.
struct SimpleSituation
{
	face::Gaze gaze;
	bool isDown = false;     // dead, or switched off
	bool isDamaged = false;  // one of the broken robots: it has no face that could show anything
};

class SimpleActing
{
public:
	// The robot has come into sight.
	void Begin(double now);

	// Something hits it.
	void Hit(bool isHard);

	// Its picture slips from now on. That can only be seen or not: the drawings have a strength of their own.
	void Slip(double seconds, double now);

	// The next drawing, every face::kStepSeconds.
	void Step(const SimpleSituation& situation, double now);

	// ---- the drawing it has now. The first of these that applies is the one to show.

	// Which way the picture slips, 0 to kSlipDrawings - 1; negative if it doesn't.
	int SlipWay() const { return slipWay_; }

	// Whether the robot still feels a hit while its picture slips.
	bool FeelsHit() const { return painSteps_ > 0; }

	// The drawing of a hit.
	bool ShowsPain() const { return showsPain_; }

	// Its eyes, for one that isn't suspicious, and for one that is.
	UsualDrawing Usual() const { return usual_; }
	SuspiciousDrawing Suspicious() const;

	// So long the picture still slips.
	double SlipSecondsLeft(double now) const { return slipEnd_ - now; }

private:
	void LookAround(double now);
	void PlanGlance(double now);
	UsualDrawing LookSomewhere(const face::Gaze& gaze, double now) const;
	static UsualDrawing Flicker();
	void Blink(double now);

	static constexpr int kNoSlip = -1;
	static constexpr int kNoBlink = -1;

	UsualDrawing usual_ = kLooksAhead;
	bool showsPain_ = false;
	int painSteps_ = 0;

	int slipWay_ = kNoSlip;
	double slipEnd_ = 0;

	double blinkAt_ = 0;
	int blinkStep_ = kNoBlink;  // 0: half shut, 1: shut, 2: half shut

	UsualDrawing glance_ = kLooksLeft;
	double glanceAt_ = 0;
	double glanceEnd_ = 0;

	face::Scan scan_;           // the eyes of a suspicious one
	double scanAt_ = 0;
};

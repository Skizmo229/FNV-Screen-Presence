// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What happens to the picture on his screen as a whole: it is red while he fights, slips when he is hit hard or
// damaged, and goes off when he dies. Every change takes some drawings, as on an old television
// (drawing/picture_faults.h draws them).
#pragma once

#include "../pose.h"

namespace face
{
class ScreenState
{
public:
	// ---- red or grey

	// atOnce: without the picture tearing. False if it is so already.
	bool Redden(bool isRed, bool atOnce);

	bool IsRed() const { return isRed_; }

	// ---- on or off

	// atOnce: it was already so when he came into sight.
	void Switch(bool on, bool atOnce);

	bool IsOn() const { return isOn_; }

	// Whether it is on its way on or off, or hasn't been drawn dark yet.
	bool IsSwitching() const;

	// One step further on or off. False when the screen is dark and has been drawn like that: there is nothing to draw.
	bool Step();

	// ---- the next drawing, in this order

	// The colours, and how far a change of them or of the screen has got.
	PictureState NextPicture();

	// The picture of a damaged robot never holds still: it slips a little most of the time, now and then a lot, and
	// always while he makes a noise. much: from the settings, 1 is as usual.
	void SlipAsDamaged(double time, bool makesNoise, double much, PictureState& picture);

	// The picture slips after a hit or a glitch, if there was one (Slip).
	void SlipFurther(double time, PictureState& picture);

	// ---- slipping

	// The picture slips from the next drawing on, and calms down over that time. strength: up to 1; the stronger one
	// counts if it slips already. lastTime: that of the last drawing.
	void Slip(double strength, double seconds, double lastTime);

private:
	static constexpr int kNotSwitching = -1;

	bool isRed_ = false;
	int tearStep_ = kTearSteps;    // of the last change of colour; kTearSteps: it is over

	bool isOn_ = true;
	int offStep_ = kNotSwitching;  // how far the screen has gone off
	bool isDarkDrawn_ = false;

	double slip_ = 0;              // how badly
	double slipBegan_ = 0;
	double slipEnd_ = 0;
	double slipSeconds_ = 0;       // one that begins with the next drawing; 0: none does

	double burstAt_ = 0;           // when the picture of a damaged robot slips a lot
	double burstEnd_ = 0;
};
}

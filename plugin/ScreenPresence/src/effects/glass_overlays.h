// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What lies on the glass and isn't part of a picture: the reflection, on every robot's screen and on the big ones, and
// the light line that runs down over the pictures on the big screens. The game always shows both. The settings
// GlassShine and BigScreenLine hide them. As long as both are on, nothing of the game is touched.
#pragma once

#include "look_timer.h"

class GlassOverlays
{
public:
	// Every frame. now: in seconds.
	void Frame(double now);

	// Another game is about to be loaded: what is there has to be looked at anew.
	void Leave();

private:
	LookTimer lookTimer_;
	int hiddenCount_ = 0;        // in the last look, for the log
	bool someAreHidden_ = false;  // or may be: they have to be shown again before the work is done
};

extern GlassOverlays g_glassOverlays;

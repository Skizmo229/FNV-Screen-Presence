// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The time for a face that follows a voice: it stands still while that voice is paused, so that lips and voice stay
// together. Used by everything that follows voices (voices.h says when one is paused).
#pragma once

#include <windows.h>

namespace engine
{
	class VoiceClock
	{
	public:
		// The time of the face for the real time (util/clock.h). Once per frame, or more often.
		LONGLONG At(LONGLONG realTime);

		// The voice stands still from now on, or goes on. True when it goes on after a pause.
		bool Stop(bool stop);

		// How long the last pause was.
		double LastPauseSeconds() const;

	private:
		LONGLONG lost_ = 0;             // so long it has stood still in all
		LONGLONG lostBeforePause_ = 0;  // as much of that was before the last pause
		LONGLONG lastTime_ = 0;         // the real time of the last frame
		bool stopped_ = false;
	};
}

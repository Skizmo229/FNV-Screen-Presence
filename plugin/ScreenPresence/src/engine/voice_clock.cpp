// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See voice_clock.h.
#include "voice_clock.h"

LONGLONG engine::VoiceClock::At(LONGLONG realTime)
{
	if (stopped_)
		lost_ += realTime - lastTime_;
	lastTime_ = realTime;
	return realTime - lost_;
}

bool engine::VoiceClock::Stop(bool stop)
{
	if (stop && !stopped_)
		lostBeforePause_ = lost_;
	const bool goesOn = stopped_ && !stop;
	stopped_ = stop;
	return goesOn;
}

double engine::VoiceClock::LastPauseSeconds() const
{
	return (lost_ - lostBeforePause_) / 1e7;
}

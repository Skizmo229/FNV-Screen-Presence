// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See screen_keeper.h.
#include "screen_keeper.h"

#include "../engine/idles.h"
#include "../engine/references.h"
#include "../engine/scene.h"
#include "../util/log.h"

namespace
{
	constexpr float kVisible = 0.5f;  // at least so much of the picture is seen, from 0 to 1

	// All in seconds.
	constexpr double kBetweenLooks = 0.05;
	constexpr double kChangeOfIdles = 0.15;  // it may be hidden so long while one idle follows on another
	constexpr double kUntilAskedAgain = 0.5;
	constexpr double kUntilNextTry = 0.7;
	constexpr double kUntilLaterTry = 5;
	constexpr double kLongestHold = 2;  // so long the face stays while it isn't brought back

	constexpr int kFirstTries = 5;  // after so many it is tried less often, and the log is silent
}

void ScreenKeeper::Frame(double now, bool gamePaused)
{
	if (!*info_.isOn)
		Leave();
	if (!*info_.isOn || gamePaused)
		return;
	void* const screen = engine::SwitchedOnHere(info_.screens);
	pictures_.Frame(screen, info_.file, now);
	if (now >= lookAt_)
		Look(screen, now);
	if (pictures_.AreTaken())
		pictures_.Show(IsToBeHeld(screen, now));
}

// While the game changes from one of the face's idles to the next, the face stays.
bool ScreenKeeper::IsToBeHeld(void* screen, double now)
{
	if (!pictures_.FaceFades())
	{
		fadesSince_ = 0;
		return false;
	}
	if (!fadesSince_)
	{
		fadesSince_ = now;
		isExpectedBack_ = IsItsOwn(engine::PickIdle(screen));
	}
	return isExpectedBack_ && !isMeantHidden_ && now - fadesSince_ < kLongestHold;
}

// Sees whether the face is there, and brings it back.
void ScreenKeeper::Look(void* screen, double now)
{
	lookAt_ = now + kBetweenLooks;
	const float visibility = !screen               ? -1 :
	                         pictures_.AreTaken() ? pictures_.FaceWanted() :
	                                                engine::VisibilityOf(screen, info_.file);
	if (visibility < 0 || visibility >= kVisible)
	{
		NoticeVisible(now, visibility > 0);
		return;
	}
	if (!hiddenSince_)
		hiddenSince_ = now;
	if (now - hiddenSince_ < kChangeOfIdles || now < tryAt_)
		return;
	const uint32_t wantedIdle = engine::PickIdle(screen);
	if (IsItsOwn(wantedIdle))
		StartIdle(screen, wantedIdle, now);
	else
		LeaveHidden(screen, wantedIdle, now);
}

// It is seen, or there is no screen here on which it could be.
void ScreenKeeper::NoticeVisible(double now, bool isOnScreen)
{
	if (tries_ && isOnScreen)
		Log("%s: his picture is back on the screen, %.2f s after it had gone", info_.name, now - hiddenSince_);
	hiddenSince_ = 0;
	tryAt_ = 0;
	tries_ = 0;
	isMeantHidden_ = false;
}

bool ScreenKeeper::IsItsOwn(uint32_t idle) const
{
	return idle == info_.waitingIdle || idle == info_.talkingIdles[0] || idle == info_.talkingIdles[1];
}

void ScreenKeeper::LeaveHidden(void* screen, uint32_t wantedIdle, double now)
{
	if (!isMeantHidden_)
		Log("%s: his picture is hidden, and the game wants it so (idle %08X, it would choose %08X)", info_.name,
		    engine::IdlesOn(screen).playing, wantedIdle);
	isMeantHidden_ = true;
	tryAt_ = now + kUntilAskedAgain;
}

// If the first try doesn't help, what plays is stopped before the next one.
void ScreenKeeper::StartIdle(void* screen, uint32_t wantedIdle, double now)
{
	const engine::Idles idles = engine::IdlesOn(screen);
	++tries_;
	const bool isStarted = engine::PlayIdle(screen, info_.waitingIdle, tries_ > 1);
	if (tries_ <= kFirstTries)
		Log("%s: his picture is hidden although his screen is on (idle %08X, next %08X, the game would choose %08X): "
		    "%s, try %d",
		    info_.name, idles.playing, idles.next, wantedIdle,
		    isStarted ? "his idle is started again" : "can't start his idle", tries_);
	tryAt_ = now + (tries_ < kFirstTries ? kUntilNextTry : kUntilLaterTry);
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See red_alert.h.
#include "red_alert.h"

#include "../faces/face_limits.h"
#include "../settings/config.h"
#include "../util/random.h"

#include <cmath>

namespace
{
	constexpr double kRedAfterFightSeconds = 2.5;

	// From one robot to the next, when several turn at once; after the longest it begins anew.
	constexpr Range kBetweenBeats = {0.13, 0.23};
	constexpr double kLongestBeat = 0.5;

	// If the red drawings aren't there by then, or no step has come, it changes without tearing.
	constexpr double kLongestTearSeconds = 2;
}

bool RedAlert::IsCalledFor(engine::ActorState state, bool isRed, double now)
{
	const bool fights = state == engine::ActorState::kFighting;
	const bool diedRed = state == engine::ActorState::kDown && isRed;
	if (g_config.redAlert && (fights || diedRed))
		foughtAt_ = now;
	return now - foughtAt_ < kRedAfterFightSeconds;
}

const char* ColourNews(bool isRed, bool isNew)
{
	if (!isRed)
		return "the fight is over: grey";
	return isNew ? "already in a fight: red" : "in a fight: red";
}

bool ColourTurn::Follow(bool toRed, bool isNew, bool isRedReady, double now, double& lastBeat)
{
	if (toRed == isRed_)
	{
		turnsAt_ = 0;
		return false;
	}
	if (!IsPlanned() && !isNew)
	{
		lastBeat = fmod(lastBeat + RandomBetween(kBetweenBeats), kLongestBeat);
		beat_ = lastBeat;
		turnsAt_ = now + beat_;
	}
	if (now < turnsAt_)
		return false;
	isRed_ = toRed;
	turnsAt_ = 0;
	if (!isNew && g_config.redAlertTear)
	{
		tearStep_ = 0;
		tearBegan_ = now;
		// All of them wait until the red drawings are there. So as not to go on in the same moment then, each has its
		// beat once more.
		stepsToWait_ = isRedReady ? 0 : static_cast<int>(beat_ / face::kStepSeconds);
	}
	return true;
}

void ColourTurn::Step(bool isLive, bool isRedReady, double now)
{
	if (!IsTearing())
		return;
	const bool isLate = now - tearBegan_ > kLongestTearSeconds;
	if (isLive || isLate)
	{
		tearStep_ = kNotTearing;
		return;
	}
	if (!isRedReady)
		return;
	if (stepsToWait_ > 0)
		--stepsToWait_;
	else if (++tearStep_ >= face::kTearSteps)
		tearStep_ = kNotTearing;
}

int ColourTurn::TearStep() const
{
	return isRed_ ? tearStep_ : face::kTearSteps - 1 - tearStep_;
}

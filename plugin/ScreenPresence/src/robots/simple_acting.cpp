// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See simple_acting.h. All times are in seconds.
#include "simple_acting.h"

#include "../faces/acting/pain.h"
#include "../settings/config.h"
#include "../util/random.h"

#include <algorithm>

namespace
{
	// ---- blinking
	constexpr int kBlinkSteps = 3;
	constexpr Range kFirstBlink = {0.5, 5};
	constexpr Range kBetweenBlinks = {2.2, 7};

	// ---- glances
	constexpr Range kFirstGlance = {1, 9};
	constexpr Range kGlanceLasts = {0.7, 2.2};
	constexpr Range kBetweenGlances = {4, 13};
	constexpr int kFarToSide = 2;  // so far to a side the player has to be, or the robot turned, that its eyes go there

	// ---- being suspicious
	constexpr Range kLooksToSide = {0.8, 1.9};
	constexpr Range kLooksStraight = {0.4, 0.8};
}

void SimpleActing::Begin(double now)
{
	blinkAt_ = now + RandomBetween(kFirstBlink);
	glanceAt_ = now + RandomBetween(kFirstGlance);
}

void SimpleActing::Hit(bool isHard)
{
	painSteps_ = isHard ? face::kHardHitSteps : (std::max)(painSteps_, face::kHitSteps);
}

void SimpleActing::Slip(double seconds, double now)
{
	slipEnd_ = (std::max)(slipEnd_, now + seconds);
}

void SimpleActing::Step(const SimpleSituation& situation, double now)
{
	LookAround(now);
	slipWay_ = now < slipEnd_ ? static_cast<int>(RandomIndex(kSlipDrawings)) : kNoSlip;
	PlanGlance(now);
	usual_ = LookSomewhere(situation.gaze, now);
	showsPain_ = false;
	const bool feltHit = FeelsHit();
	painSteps_ = (std::max)(painSteps_ - 1, 0);
	if (feltHit && !situation.isDamaged)
	{
		showsPain_ = FeelsHit();
		usual_ = showsPain_ || situation.isDown ? kEyesClosed : kEyesHalfShut;
	}
	else if (situation.isDown)
		usual_ = kEyesClosed;
	else if (situation.isDamaged && g_config.brokenGlitches)
		usual_ = Flicker();
	else
		Blink(now);
}

SuspiciousDrawing SimpleActing::Suspicious() const
{
	if (usual_ == kEyesClosed || usual_ == kEyesHalfShut)
		return kSuspiciousEyesClosed;
	if (scan_.side == 0)
		return kNarrowsEyes;
	return scan_.side < 0 ? kPeersLeft : kPeersRight;
}

void SimpleActing::LookAround(double now)
{
	if (now < scanAt_)
		return;
	scan_.LookElsewhere(RandomBetween(0, 1));
	scanAt_ = now + RandomBetween(scan_.side ? kLooksToSide : kLooksStraight);
}

void SimpleActing::PlanGlance(double now)
{
	if (now < glanceAt_)
		return;
	const double where = RandomBetween(0, 1);
	glance_ = where < 0.4 ? kLooksLeft : where < 0.8 ? kLooksRight : kPassingMood;
	glanceEnd_ = now + RandomBetween(kGlanceLasts);
	glanceAt_ = glanceEnd_ + RandomBetween(kBetweenGlances);
}

// Its eyes follow the player or the turn of its body, if that is far enough to a side; else it glances around.
UsualDrawing SimpleActing::LookSomewhere(const face::Gaze& gaze, double now) const
{
	if (!gaze.aside && !gaze.follows)
		return now < glanceEnd_ ? glance_ : kLooksAhead;
	if (gaze.side <= -kFarToSide)
		return kLooksLeft;
	return gaze.side >= kFarToSide ? kLooksRight : kLooksAhead;
}

// The picture of a damaged robot goes to and fro between the drawings, each of which has slipped in another way. With a
// low setting it mostly holds still.
UsualDrawing SimpleActing::Flicker()
{
	if (!Chance(g_config.brokenGlitches / 100.0))
		return kLooksAhead;
	const double which = RandomBetween(0, 1);
	if (which < 0.55)
		return kLooksAhead;
	if (which < 0.8)
		return kEyesHalfShut;
	if (which < 0.9)
		return kLooksLeft;
	return which < 0.96 ? kLooksRight : kPassingMood;
}

void SimpleActing::Blink(double now)
{
	if (blinkStep_ == kNoBlink && now >= blinkAt_)
		blinkStep_ = 0;
	if (blinkStep_ == kNoBlink)
		return;
	usual_ = blinkStep_ == 1 ? kEyesClosed : kEyesHalfShut;
	if (++blinkStep_ < kBlinkSteps)
		return;
	blinkStep_ = kNoBlink;
	blinkAt_ = now + RandomBetween(kBetweenBlinks);
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See waiting_face.h. All times are in seconds.
#include "waiting_face.h"

#include <algorithm>

namespace face
{
namespace
{
	// ---- blinking
	constexpr int kBlinkSteps = 3;
	constexpr Range kBetweenBlinks = {2.2, 6};
	constexpr double kSecondBlinkChance = 0.15;  // that he blinks twice in a row
	constexpr double kSecondBlinkAfter = 0.3;
	constexpr Range kGrinsAgainAfter = {0.5, 2};

	// ---- glances. Eyes that wander too often look restless, so he looks around by himself only every few seconds, and
	// hardly ever while the player is there to be looked at.
	constexpr Range kGlanceLasts = {0.7, 2};
	constexpr Range kBetweenGlances = {4, 10};
	constexpr Range kGlanceFromPlayerLasts = {0.4, 0.9};
	constexpr Range kBetweenGlancesFromPlayer = {7, 16};
	constexpr double kStaysWithPlayerChance = 0.4;
	constexpr Range kStaysWithPlayer = {5, 12};

	// ---- moods
	constexpr Range kMoodLasts = {1, 2.6};
	constexpr Range kBetweenMoods = {6, 14};
	constexpr Range kKeepsLook = {1.2, 2.6};  // of his last line

	// ---- being suspicious
	constexpr Range kLooksToSide = {0.9, 1.9};
	constexpr Range kLooksAhead = {0.4, 0.8};
	constexpr int kScanReach = 2;            // how far to a side
	constexpr double kGlanceWaits = 3;       // glances and moods come this much later once he is calm again
	constexpr double kMoodWaits = 4;

	// ---- dreaming
	constexpr Range kDreams = {3, 6};
	constexpr Range kBetweenDreams = {4, 8};
	constexpr Range kDreamsAfterLine = {1, 4};  // first he looks at the player for a while

	// The same mouth in another shape: what had no smile has none.
	int WithShape(int mouth, Mouth shape)
	{
		return mouth >= kGrim ? kGrim + shape : shape;
	}

	const Expression& UsualLook(const Manners& manners, bool isRed, bool isSuspicious, bool isDreaming)
	{
		if (isRed)
			return manners.fighting;  // without a smile between his lines
		if (isSuspicious)
			return manners.suspicious;
		return isDreaming ? manners.dreaming : manners.calm;
	}

	// To which side his eyes should go. A turn of his body takes them along. Otherwise somebody who is suspicious looks
	// around, and the others look at the player.
	int WantedSide(const Gaze& gaze, bool isSuspicious, const Scan& scan)
	{
		if (gaze.aside)
			return gaze.side;
		if (isSuspicious)
			return kScanReach * scan.side;
		return gaze.follows ? gaze.side : 0;
	}
}

void WaitingFace::Plan(double from, const FirstTimes& times)
{
	blinkAt_ = from + RandomBetween(times.blink);
	glanceAt_ = from + RandomBetween(times.glance);
	moodAt_ = from + RandomBetween(times.mood);
}

void WaitingFace::KeepLook(double time, const Expression& last, const Manners& manners)
{
	const bool smiles = last.mouth < kGrim;
	const bool hasOpenEyes = last.eyes != kEyesHalf && last.eyes != kEyesShut && last.eyes != kEyesWink;
	mood_.mouth = smiles ? kMouthClosed : kGrim + kMouthClosed;
	mood_.eyes = hasOpenEyes ? last.eyes : smiles ? manners.eyesAfterSmile : kEyesOpen;
	mood_.brows = last.brows;
	moodEnd_ = time + RandomBetween(kKeepsLook);
	glanceEnd_ = 0;
	isDreaming_ = false;
	dreamTurnAt_ = moodEnd_ + RandomBetween(kDreamsAfterLine);
}

Expression WaitingFace::Next(const WaitingMoment& now)
{
	const bool canDream = now.manners.dreams && !now.isRed;
	if (canDream && now.time >= dreamTurnAt_)
		TakeTurnsDreaming(now);
	const bool isDreaming = canDream && isDreaming_;
	const bool isSuspicious = now.isSuspicious && !now.isRed && !now.manners.broken;
	Expression expression = UsualLook(now.manners, now.isRed, isSuspicious, isDreaming);
	if (isSuspicious)
	{
		glanceAt_ = (std::max)(glanceAt_, now.time + kGlanceWaits);
		moodAt_ = (std::max)(moodAt_, now.time + kMoodWaits);
	}
	PlanGlance(now);
	if (now.time >= moodAt_ && !isSuspicious)
		PlanMood(now);
	const bool glances = now.time < glanceEnd_ && !now.gaze.aside && !isSuspicious;
	if (glances)
		expression.eyes = glance_;
	if (now.time < moodEnd_)
		expression = mood_;
	if (isSuspicious && now.time >= scanAt_)
		LookAround(now);
	now.eyes.GoTowards(WantedSide(now.gaze, isSuspicious, scan_));
	if (!isDreaming && !glances && !now.manners.broken)
		expression.eyes = DirectEyes(static_cast<Eyes>(expression.eyes), now);
	Blink(now, isDreaming, expression);
	// He shuts a wide open mouth to blink, and grins again a moment later.
	if (IsWideOpen(expression.mouth) && now.time < mouthShutUntil_)
		expression.mouth = WithShape(expression.mouth, kMouthClosed);
	// From a shut mouth to the grin of his dreams there is one drawing in between.
	if (canDream && IsWideOpen(expression.mouth) != IsWideOpen(now.last.mouth) && now.last.mouth % kGrim != kMouthHalf)
		expression.mouth = WithShape(expression.mouth, kMouthHalf);
	return expression;
}

void WaitingFace::TakeTurnsDreaming(const WaitingMoment& now)
{
	if (dreamTurnAt_ > 0)
		blinkStep_ = 0;  // he blinks when he turns to the other look
	isDreaming_ = !isDreaming_;
	dreamTurnAt_ = now.time + RandomBetween(isDreaming_ ? kDreams : kBetweenDreams);
}

// Lets him glance somewhere when it is time for that, or put it off because he would rather look at the player.
void WaitingFace::PlanGlance(const WaitingMoment& now)
{
	const bool follows = now.gaze.follows;
	if (now.time >= glanceAt_ && follows && Chance(kStaysWithPlayerChance))
		glanceAt_ = now.time + RandomBetween(kStaysWithPlayer);
	if (now.time < glanceAt_)
		return;
	const double where = RandomBetween(0, 1);
	glance_ = where < 0.4 ? kEyesLeft : where < 0.8 ? kEyesRight : kEyesUp;
	glanceEnd_ = now.time + RandomBetween(follows ? kGlanceFromPlayerLasts : kGlanceLasts);
	glanceAt_ = glanceEnd_ + RandomBetween(follows ? kBetweenGlancesFromPlayer : kBetweenGlances);
}

void WaitingFace::PlanMood(const WaitingMoment& now)
{
	const Expression* moods = now.isRed ? now.manners.passingInFight : now.manners.passing;
	mood_ = moods[RandomIndex(Manners::kPassingMoods)];
	moodEnd_ = now.time + RandomBetween(kMoodLasts);
	moodAt_ = moodEnd_ + RandomBetween(kBetweenMoods);
}

void WaitingFace::LookAround(const WaitingMoment& now)
{
	scan_.LookElsewhere(RandomBetween(0, 1));
	scanAt_ = now.time + RandomBetween(scan_.side ? kLooksToSide : kLooksAhead);
}

// The same kind of eyes, looking where they should. Those that say something else (happy, wide) are left alone.
Eyes WaitingFace::DirectEyes(Eyes eyes, const WaitingMoment& now) const
{
	if (eyes == kEyesLazy || (eyes == kEyesStern && now.eyes.Side()))
		return now.eyes.Narrowed();
	if (eyes != kEyesOpen)
		return eyes;
	if (now.eyes.Side())
		return now.eyes.Open();
	if (!now.gaze.follows || now.gaze.aside || !now.gaze.up)
		return kEyesOpen;
	return now.gaze.up > 0 ? kEyesUp : kEyesDown;
}

void WaitingFace::Blink(const WaitingMoment& now, bool isDreaming, Expression& expression)
{
	if (blinkStep_ == kNoBlink && now.time >= blinkAt_ && !isDreaming)
		blinkStep_ = 0;
	if (blinkStep_ == kNoBlink)
		return;
	expression.eyes = blinkStep_ == 1 ? kEyesShut : kEyesHalf;
	mouthShutUntil_ = now.time + kStepSeconds;
	if (++blinkStep_ < kBlinkSteps)
		return;
	blinkStep_ = kNoBlink;
	const bool blinksAgain = Chance(kSecondBlinkChance);
	blinkAt_ = now.time + (blinksAgain ? kSecondBlinkAfter : RandomBetween(kBetweenBlinks));
	mouthShutUntil_ = now.time + (isDreaming ? 2 * kStepSeconds : RandomBetween(kGrinsAgainAfter));
}
}

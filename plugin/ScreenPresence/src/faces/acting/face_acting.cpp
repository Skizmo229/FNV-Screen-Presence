// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See face_acting.h.
#include "face_acting.h"

#include "../face_file.h"
#include "../spoken_line.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace face
{
namespace
{
	constexpr double kRounding = 1e-6;  // of a step: a drawing isn't late because of a rounded time

	// Brows never jump: from one drawing to the next they move so far, and turn by one.
	constexpr int kFastestBrow = 4;
	constexpr int kFastestBrowTurn = 1;

	// While he talks he looks at the player, unless that one stands so far to a side.
	constexpr int kLooksAwayFrom = 2;

	// When he dies his head sinks to the side to which it was hit last.
	constexpr double kSinkDegrees = 2.5;
	constexpr double kSinkDown = 13;

	// A damaged robot has no face that could feel anything: when it is hit its picture slips.
	constexpr double kDamagedHitSlip = 0.9;
	constexpr double kDamagedHitSeconds = 0.35;

	// After such a break nothing swings on from before.
	constexpr double kLongBreakSeconds = 1;

	int StepTowards(int from, int to, int most)
	{
		return from + std::clamp(to - from, -most, most);
	}

	Brow StepTowards(const Brow& from, const Brow& to)
	{
		return {StepTowards(from.up, to.up, kFastestBrow), StepTowards(from.turn, to.turn, kFastestBrowTurn)};
	}
}

void FaceActing::Say(const SpokenLine& line, double start)
{
	line_ = &line;
	isVoiceAwaited_ = false;
	start_ = start;
	lastStep_ = -1;
	head_.StartSoftly();
	waiting_.StopBlinking();
	waiting_.Plan(start + line.stepCount * kStepSeconds, kAfterLine);
}

void FaceActing::Hush(double now)
{
	if (!line_)
		return;
	line_ = nullptr;
	head_.StartSoftly();
	waiting_.KeepLook(now, last_, *manners_);
	waiting_.Plan(now, kAfterCutOff);
}

void FaceActing::Alert(bool isRed, bool atOnce)
{
	if (screen_.Redden(isRed, atOnce) && !line_)
		waiting_.EndMood();
}

void FaceActing::Hit(int way, bool isHard)
{
	if (manners_->broken)
		Slip(kDamagedHitSlip * options.damagedSlip, kDamagedHitSeconds);
	else if (pain_.Hit(way, isHard))
		isDueAtOnce_ = true;  // that doesn't wait for the next drawing's turn
}

void FaceActing::Slip(double strength, double seconds)
{
	screen_.Slip(strength, seconds, lastTime_);
}

bool FaceActing::Next(double now, const FaceFile& face, Pose& pose)
{
	const long long step = static_cast<long long>(floor((now - start_) / kStepSeconds + kRounding));
	if (step == lastStep_ && !isDueAtOnce_)
		return false;
	isDueAtOnce_ = false;
	lastStep_ = step;
	if (!screen_.Step())
		return false;
	const double time = start_ + step * kStepSeconds;
	const LineStep* spoken = StepOfLine(step, time);
	if (!isDrawn_ && !line_)
		waiting_.Plan(time, kAfterArrival);

	Pose next;
	next.time = time;
	Head wantedHead;
	if (spoken)
		Speak(*spoken, next.expression, wantedHead);
	else
		Wait(time, next.expression);
	FeelPain(spoken != nullptr, face.WearsHat(), next.expression);
	Die(spoken != nullptr, next.expression, wantedHead);
	KeepBrowsSteady(next.expression);
	last_ = next.expression;
	next.picture = screen_.NextPicture();
	if (manners_->broken)
	{
		const bool makesNoise = spoken && last_.mouth != kMouthClosed;
		screen_.SlipAsDamaged(time, makesNoise, options.damagedSlip, next.picture);
	}
	screen_.SlipFurther(time, next.picture);
	MoveAlong(face, wantedHead, next);
	lastTime_ = time;
	isDrawn_ = true;
	pose = std::move(next);
	return true;
}

// What his line says for this step. Null if he has none, or while his voice isn't there yet: then he goes on with what
// he did before, because a face that changes before its voice is heard gives the line away.
const LineStep* FaceActing::StepOfLine(long long step, double time)
{
	if (line_ && step >= static_cast<long long>(line_->stepCount))
	{
		line_ = nullptr;
		head_.StartSoftly();
		waiting_.KeepLook(time, last_, *manners_);
	}
	if (!line_ || step < 0)
		return nullptr;
	const LineStep* spoken = &line_->Steps()[step];
	if (spoken->waits)
	{
		isVoiceAwaited_ = true;
		return nullptr;
	}
	if (isVoiceAwaited_)
	{
		isVoiceAwaited_ = false;
		head_.StartSoftly();
	}
	return spoken;
}

void FaceActing::Speak(const LineStep& spoken, Expression& expression, Head& head)
{
	expression = spoken.GetExpression();
	head = spoken.GetHead();
	const Gaze& gaze = situation.gaze;
	const bool looksAway = gaze.aside || (gaze.follows && abs(gaze.side) >= kLooksAwayFrom);
	eyes_.GoTowards(looksAway ? gaze.side : 0);
	if (eyes_.Side() && expression.eyes == kEyesOpen)
		expression.eyes = eyes_.Open();
}

void FaceActing::Wait(double time, Expression& expression)
{
	if (!options.isLively)
	{
		expression.mouth = manners_->calm.mouth;
		return;
	}
	expression =
		waiting_.Next({time, *manners_, screen_.IsRed(), situation.isSuspicious, situation.gaze, last_, eyes_});
}

void FaceActing::FeelPain(bool speaks, bool wearsHat, Expression& expression)
{
	if (!pain_.IsFelt())
		return;
	pain_.Show(expression, speaks, wearsHat);
	Head jerk;
	if (pain_.Jerks(jerk))
		head_.Jerk(jerk);
	pain_.Pass();
}

void FaceActing::Die(bool speaks, Expression& expression, Head& head)
{
	const bool wasSinking = isSinking_;
	isSinking_ = situation.isDying && !speaks;
	if (!isSinking_)
		return;
	expression.eyes = kEyesShut;
	if (!pain_.IsFelt())
		expression.mouth = kGrim + kMouthClosed;
	head.leanDegrees = kSinkDegrees * pain_.Way();
	head.down = kSinkDown;
	if (!wasSinking)
		head_.StartSoftly();
}

void FaceActing::KeepBrowsSteady(Expression& expression) const
{
	expression.brows.left = StepTowards(last_.brows.left, expression.brows.left);
	expression.brows.right = StepTowards(last_.brows.right, expression.brows.right);
}

// His head, what hangs on it, and the smoke.
void FaceActing::MoveAlong(const FaceFile& face, const Head& wantedHead, Pose& pose)
{
	const double passed = pose.time - lastTime_;
	const bool starts = !isDrawn_ || passed > kLongBreakSeconds || passed < 0;
	pose.head = head_.Next(wantedHead, pose.time);
	pose.hanging = swinging_.Next(face, pose.head, pose.expression.mouth, pose.time, starts);
	pose.smoke.from = SmokeStart(face, pose);
	trail_.Follow(pose.smoke.from, pose.time, passed, starts);
	if (options.smokes && face.Smokes())
		pose.smoke.trail = trail_.Points();
}
}

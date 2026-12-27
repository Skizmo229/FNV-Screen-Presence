// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See screen_state.h.
#include "screen_state.h"

#include "../../util/random.h"

#include <algorithm>

namespace face
{
namespace
{
	constexpr int kDark = kOffSteps - 1;

	// ---- a damaged robot
	constexpr Range kBurstLasts = {0.1, 0.5};    // seconds
	constexpr Range kBetweenBursts = {0.8, 4};
	constexpr double kSlipWithNoise = 0.85;
	constexpr double kSlipInBurst = 0.6;
	constexpr double kSlipUsually = 0.1;
	constexpr double kMoreInFight = 1.25;
	constexpr Range kEachDrawing = {0.4, 1};     // so much of it, by chance

	// ---- one that was hit
	constexpr Range kEachDrawingOfSlip = {0.6, 1};
	constexpr double kSlipAtEnd = 0.35;          // so much of it is still there when it stops
}

bool ScreenState::Redden(bool isRed, bool atOnce)
{
	if (isRed == isRed_)
		return false;
	isRed_ = isRed;
	tearStep_ = atOnce ? kTearSteps : 0;
	return true;
}

void ScreenState::Switch(bool on, bool atOnce)
{
	if (on == isOn_)
		return;
	isOn_ = on;
	isDarkDrawn_ = false;
	if (atOnce)
		offStep_ = on ? kNotSwitching : kDark;
}

bool ScreenState::IsSwitching() const
{
	return isOn_ ? offStep_ != kNotSwitching : offStep_ < kDark || !isDarkDrawn_;
}

bool ScreenState::Step()
{
	if (!isOn_ && offStep_ < kDark)
		++offStep_;
	else if (isOn_ && offStep_ != kNotSwitching)
		--offStep_;
	if (isOn_ || offStep_ < kDark)
		return true;
	if (isDarkDrawn_)
		return false;
	isDarkDrawn_ = true;
	return true;
}

PictureState ScreenState::NextPicture()
{
	PictureState picture;
	picture.red = isRed_;
	picture.offStep = offStep_;
	if (tearStep_ < kTearSteps)
		picture.tearStep = tearStep_++;
	return picture;
}

void ScreenState::SlipAsDamaged(double time, bool makesNoise, double much, PictureState& picture)
{
	if (time >= burstAt_)
	{
		burstEnd_ = time + RandomBetween(kBurstLasts);
		burstAt_ = burstEnd_ + RandomBetween(kBetweenBursts);
	}
	const double most = makesNoise ? kSlipWithNoise : time < burstEnd_ ? kSlipInBurst : kSlipUsually;
	picture.slip = RandomBetween(kEachDrawing) * most * (isRed_ ? kMoreInFight : 1) * much;
	picture.slipSeed = RandomSeed();
}

void ScreenState::Slip(double strength, double seconds, double lastTime)
{
	const bool slipsAlready = slipSeconds_ == 0 && slipEnd_ > lastTime;
	slip_ = slipsAlready ? (std::max)(strength, slip_) : strength;
	slipSeconds_ = seconds;
}

void ScreenState::SlipFurther(double time, PictureState& picture)
{
	if (slipSeconds_ > 0)
	{
		slipBegan_ = time;
		slipEnd_ = time + slipSeconds_;
		slipSeconds_ = 0;
	}
	if (time >= slipEnd_ || picture.tearStep >= 0)  // one fault at a time
		return;
	const double left = (slipEnd_ - time) / (slipEnd_ - slipBegan_);
	const double slip = slip_ * RandomBetween(kEachDrawingOfSlip) * (kSlipAtEnd + (1 - kSlipAtEnd) * left);
	picture.slip = (std::max)(picture.slip, slip);
	picture.slipSeed = RandomSeed();
}
}

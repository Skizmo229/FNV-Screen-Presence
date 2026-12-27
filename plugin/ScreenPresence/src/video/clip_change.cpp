// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See clip_change.h.
#include "clip_change.h"

#include "../util/log.h"
#include "easing.h"

#include <algorithm>
#include <cmath>

namespace
{
	// A way of more pixels than this takes longer, up to twice the time.
	constexpr float kLongWayFrom = 30;
	constexpr float kLongWayReach = 80;

	constexpr double kFullHesitationAt = 16;  // pixels beyond calmFromPixels

	// How long the new clip takes to be seen.
	constexpr MediaTime kSoonIntoRest = FromMilliseconds(300);
	constexpr MediaTime kSoonIntoLine = FromMilliseconds(250);
	constexpr MediaTime kEyesShutting = FromMilliseconds(150);     // when it begins with his eyes shut: they do that,
	constexpr MediaTime kEyesBeforeVoice = FromMilliseconds(130);  // beginning this long before the voice,
	constexpr MediaTime kEyesNeed = FromMilliseconds(170);         // or if that is there already, so long after it

	// A slow movement doesn't need a new picture every time.
	constexpr float kLeastPixels = 0.3f;
	constexpr float kLeastShare = 0.02f;
}

void Arrival::HurryTo(MediaTime voiceStart)
{
	voiceAt = voiceStart + (look == Look::kAtVoice ? kEyesNeed : 0);
}

void ClipChange::Begin(const PixelBuffer& from, const PixelBuffer& to, int width, int height, int blendMs)
{
	morph_.Begin(from, to, width, height);
	expectedMs_ = 0;
	running_ = true;
	beganAt_ = 0;
	cameFrom_ = 0;
	asked_ = Progress();
	length_ = FromMilliseconds(blendMs);
}

bool ClipChange::Update(MediaTime now, const Arrival& arrival, bool fresh, int width, int height, PixelBuffer& newest,
                        PixelBuffer& shown)
{
	if (fresh && newest.size() != shown.size())  // nothing was there, or a clip of another size: no way leads from it
		running_ = false;
	else if (fresh && expectedMs_)
		Begin(shown, newest, width, height, expectedMs_);
	if (fresh)
		expectedMs_ = 0;
	if (!running_)
	{
		if (fresh)
			shown.swap(newest);
		return fresh;
	}
	const bool drawn = morph_.Take(shown);
	if (!beganAt_ && morph_.MovementKnown())
		SetOff(now, arrival);
	if (!beganAt_ || morph_.Busy())
		return drawn;
	if (now >= endAt_)
	{
		shown = newest;
		running_ = false;
		return true;
	}
	const Progress progress = ProgressAt(now, arrival);
	if (fresh || IsWorthDrawing(progress))
	{
		asked_ = progress;
		morph_.Ask(newest, progress.way, progress.share);
	}
	return drawn;
}

// It is known how far he has to go: decides how long he takes.
void ClipChange::SetOff(MediaTime now, const Arrival& arrival)
{
	beganAt_ = now;
	const float farthest = morph_.FarthestPixels();
	calm_ = arrival.calm && tuning_.slowRest;
	if (calm_)
		length_ += CalmLength(morph_.MeanPixels());
	else
	{
		const float longer = std::clamp((farthest - kLongWayFrom) / kLongWayReach, 0.f, 1.f);
		length_ = static_cast<MediaTime>(length_ * (1 + longer));
	}
	if (calm_ && arrival.look == Arrival::Look::kSoon)
		length_ = std::min(length_, FromMilliseconds(tuning_.cutOffMs));
	endAt_ = now + length_;
	if (arrival.voiceAt)
		endAt_ = std::max(endAt_, arrival.voiceAt + FromMilliseconds(tuning_.arrivalMs));
	Log("player: moves %.0f pixels in %.0f ms", farthest, ToMilliseconds(endAt_ - now));
}

// How much longer than restBlendMs he takes to come to rest.
MediaTime ClipChange::CalmLength(float meanPixels)
{
	const double beyond = std::max(0.0, meanPixels - tuning_.calmFromPixels);
	hesitation_ = tuning_.calmHesitation * std::min(1.0, beyond / kFullHesitationAt);
	const double part = 1 - exp(-beyond / tuning_.calmReachPixels);
	return static_cast<MediaTime>(static_cast<double>(FromMilliseconds(tuning_.calmMoreMs)) * part);
}

ClipChange::Progress ClipChange::ProgressAt(MediaTime now, const Arrival& arrival) const
{
	const double time = static_cast<double>(now - beganAt_) / static_cast<double>(std::max(1LL, endAt_ - beganAt_));
	double way = Ease(time);
	if (calm_)
	{
		way = Ease(pow(std::max(0.0, time), 1 + hesitation_));
		const double left = 1 - std::min(1.0, time);
		way += tuning_.calmEvenShare * (1 - left * left - way);
	}
	Progress progress;
	progress.way = cameFrom_ + (1 - cameFrom_) * static_cast<float>(way);
	progress.share = ShareAt(now, arrival, progress.way);
	return progress;
}

float ClipChange::ShareAt(MediaTime now, const Arrival& arrival, float way) const
{
	const double sinceBegin = static_cast<double>(now - beganAt_);
	switch (arrival.look)
	{
	case Arrival::Look::kSoon:
		if (calm_)
			way = std::max(way, Ease(sinceBegin / kSoonIntoRest));
		if (arrival.voiceAt)
			way = std::max(way, Ease(sinceBegin / kSoonIntoLine));
		return way;
	case Arrival::Look::kAtVoice:
		if (arrival.voiceAt)
			way = Ease(static_cast<double>(now - (arrival.voiceAt - kEyesBeforeVoice)) / kEyesShutting);
		return way;
	case Arrival::Look::kWithMovement:
		break;
	}
	return way;
}

bool ClipChange::IsWorthDrawing(const Progress& progress) const
{
	return std::fabs(progress.way - asked_.way) * morph_.FarthestPixels() >= kLeastPixels ||
	       std::fabs(progress.share - asked_.share) >= kLeastShare;
}

void ClipChange::Hurry(MediaTime voiceStart, Arrival& arrival)
{
	cameFrom_ = ProgressAt(voiceStart, arrival).way;
	beganAt_ = voiceStart;
	arrival.HurryTo(voiceStart);
	const MediaTime rest = static_cast<MediaTime>(length_ * (1 - cameFrom_));
	endAt_ = std::max(arrival.voiceAt + FromMilliseconds(tuning_.arrivalMs), voiceStart + rest);
}

void ClipChange::Stop()
{
	morph_.Close();
	expectedMs_ = 0;
	running_ = false;
}

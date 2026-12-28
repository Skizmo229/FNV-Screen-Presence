// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See clip_change.h.
#include "clip_change.h"

#include "../util/log.h"
#include "easing.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
	// A way of more pixels than this takes longer, up to twice the time.
	constexpr float kLongWayFrom = 30;
	constexpr float kLongWayReach = 80;

	constexpr double kFullHesitationAt = 16;  // pixels beyond calmFromPixels

	// How long the new clip takes to be seen.
	constexpr MediaTime kSoonIntoRest = FromMilliseconds(300);
	constexpr MediaTime kSoonIntoLine = FromMilliseconds(250);
	constexpr MediaTime kEyesShutting = FromMilliseconds(150);     // his eyes, if they wait: so long they take to shut,
	constexpr MediaTime kEyesBeforeVoice = FromMilliseconds(130);  // beginning this long before the voice,
	constexpr MediaTime kEyesNeed = FromMilliseconds(170);         // or if that is there already, so long after it

	// If the clip begins with a movement of his head, he begins with it so long before, and the clip has caught up with
	// him so long after. With the same time on both sides he is never faster than half as fast as the clip.
	constexpr MediaTime kGetsAhead = FromMilliseconds(300);
	constexpr MediaTime kIsCaughtUp = FromMilliseconds(300);

	// A slow movement doesn't need a new picture every time.
	constexpr float kLeastPixels = 0.3f;
	constexpr float kLeastShare = 0.02f;
}

void Arrival::HurryTo(MediaTime voiceStart)
{
	voiceAt = voiceStart + (eyesWait ? kEyesNeed : 0);
}

void ClipChange::Expect(int blendMs, VideoFrame later)
{
	expectedMs_ = blendMs;
	later_ = std::move(later);
}

void ClipChange::Begin(const PixelBuffer& from, const PixelBuffer& to, int width, int height, int blendMs)
{
	morph_.Begin(from, to, width, height, std::move(later_.pixels));
	expectedMs_ = 0;
	running_ = true;
	beganAt_ = 0;
	cameFrom_ = 0;
	mostAhead_ = 0;
	clipMoves_ = false;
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
	{
		expectedMs_ = 0;
		newestAt_ = now;
	}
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
	if (now >= endAt_ && !AheadAt(now))
	{
		shown = newest;
		running_ = false;
		return true;
	}
	const Progress progress = ProgressAt(now, arrival);
	if (fresh || IsWorthDrawing(progress))
	{
		asked_ = progress;
		morph_.Ask(newest, progress.way, progress.seen, progress.ahead);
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
	PlanAhead(now, arrival);
	Log("player: moves %.0f pixels in %.0f ms, his head at most %.0f ahead", farthest, ToMilliseconds(endAt_ - now),
	    mostAhead_ * morph_.MeanPixelsAfter());
}

// The clip will begin to move at once, at full speed. Before that he speeds up in its direction, and after it he falls
// back until he is where the clip is. Both are parabolas, and he is as fast at the end of the one as at the beginning of
// the other, together with the clip.
void ClipChange::PlanAhead(MediaTime now, const Arrival& arrival)
{
	if (calm_ || clipMoves_ || !later_.time || arrival.voiceAt <= now)
		return;
	clipMovesAt_ = arrival.voiceAt;
	getsAheadFor_ = std::min(kGetsAhead, arrival.voiceAt - now);
	const double before = ToSeconds(getsAheadFor_);
	const double after = ToSeconds(kIsCaughtUp);
	mostAhead_ = static_cast<float>(before * after / (before + after) / 2 / ToSeconds(later_.time));
}

float ClipChange::AheadAt(MediaTime now) const
{
	if (!mostAhead_)
		return 0;
	const double away = static_cast<double>(now - clipMovesAt_) /
	                    static_cast<double>(now < clipMovesAt_ ? -getsAheadFor_ : kIsCaughtUp);
	const double left = now >= clipMovesAt_ && !clipMoves_ ? 1 : std::max(0.0, 1 - away);
	return mostAhead_ * static_cast<float>(left * left);
}

void ClipChange::ClipMoves(MediaTime now)
{
	mostAhead_ = AheadAt(now);
	clipMovesAt_ = now;
	clipMoves_ = true;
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
	// He falls back only when the clip has gone on: between two of its pictures he would move backwards.
	progress.ahead = AheadAt(clipMoves_ ? std::max(clipMovesAt_, newestAt_) : now);
	progress.seen = SeenAt(now, arrival, progress.way);
	return progress;
}

FaceMorph::Seen ClipChange::SeenAt(MediaTime now, const Arrival& arrival, float way) const
{
	FaceMorph::Seen seen{way, way};
	if (arrival.look == Arrival::Look::kSoon)
	{
		const double sinceBegin = static_cast<double>(now - beganAt_);
		if (calm_)
			seen.face = std::max(seen.face, Ease(sinceBegin / kSoonIntoRest));
		if (arrival.voiceAt)
			seen.face = std::max(seen.face, Ease(sinceBegin / kSoonIntoLine));
		seen.eyes = seen.face;
	}
	if (arrival.eyesWait && arrival.voiceAt)
		seen.eyes = Ease(static_cast<double>(now - (arrival.voiceAt - kEyesBeforeVoice)) / kEyesShutting);
	return seen;
}

FaceMorph::Seen ClipChange::Seen() const
{
	if (expectedMs_)
		return {0, 0};
	return running_ ? asked_.seen : FaceMorph::Seen{1, 1};
}

bool ClipChange::IsWorthDrawing(const Progress& progress) const
{
	return std::fabs(progress.way - asked_.way) * morph_.FarthestPixels() >= kLeastPixels ||
	       std::fabs(progress.ahead - asked_.ahead) * morph_.MeanPixelsAfter() >= kLeastPixels ||
	       std::fabs(progress.seen.face - asked_.seen.face) >= kLeastShare ||
	       std::fabs(progress.seen.eyes - asked_.seen.eyes) >= kLeastShare;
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
	Expect(0);
	running_ = false;
}

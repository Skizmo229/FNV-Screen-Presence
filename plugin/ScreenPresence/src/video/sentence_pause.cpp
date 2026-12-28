// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See sentence_pause.h.
#include "sentence_pause.h"

#include <algorithm>
#include <cmath>

namespace
{
	// He slows down over this much of the clip. If he may rest so soon that the voice isn't over yet, over less.
	constexpr double kLongestSlowWay = 0.1;
	constexpr double kShortestSlowWay = 0.03;
	constexpr double kSlowsBeforeVoiceEnds = 0.05;  // at most

	constexpr double kNearlyOver = 0.06;  // seconds: one picture and a half
}

void SentencePause::Plan(MediaTime began, MediaTime voiceLength, MediaTime restsAt, MediaTime clipLength)
{
	Clear();
	if (restsAt <= 0 || restsAt >= clipLength)
		return;
	planned_ = true;
	began_ = began;
	restsAt_ = ToSeconds(restsAt);
	fastWay_ = ToSeconds(clipLength - restsAt);
	slowWay_ = std::clamp(restsAt_ - ToSeconds(voiceLength) + kSlowsBeforeVoiceEnds, kShortestSlowWay, kLongestSlowWay);
	slowsAt_ = began + FromSeconds(restsAt_ - slowWay_);
}

void SentencePause::Announce(MediaTime now, MediaTime voiceAt)
{
	voiceAt_ = voiceAt;
	speedsUpFrom_ = std::max(now, slowsAt_);
}

// Both ways are exponential curves. The one goes on at the speed of the video and gets slower and slower; the other is
// the same thing backwards. In between, both hardly move.
MediaTime SentencePause::MomentAt(MediaTime now) const
{
	if (!planned_ || now < slowsAt_)
		return now - began_;
	double moment = restsAt_ - slowWay_ * exp(-ToSeconds(now - slowsAt_) / slowWay_);
	if (speedsUpFrom_)
	{
		const double all = ToSeconds(voiceAt_ - speedsUpFrom_);
		const double left = std::max(0.0, ToSeconds(voiceAt_ - now));
		const double atFirst = all > 0 ? exp(-all / fastWay_) : 0;
		moment += fastWay_ * (exp(-left / fastWay_) - atFirst) / (1 - atFirst);
	}
	// If the game doesn't take longer than the video, there is nothing to slow down.
	const double clipLength = restsAt_ + fastWay_;
	if (speedsUpFrom_)
		moment = std::max(moment, clipLength - ToSeconds(voiceAt_ - now));
	return std::min(now - began_, FromSeconds(std::min(moment, clipLength)));
}

bool SentencePause::NearlyOver(MediaTime now) const
{
	return ToSeconds(MomentAt(now)) > restsAt_ + fastWay_ - kNearlyOver;
}

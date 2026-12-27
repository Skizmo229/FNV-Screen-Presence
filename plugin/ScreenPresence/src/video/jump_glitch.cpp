// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See jump_glitch.h.
#include "jump_glitch.h"

#include "../util/log.h"
#include "easing.h"

#include <algorithm>
#include <cmath>

namespace
{
	constexpr MediaTime kBetweenSounds = FromMilliseconds(500);
	constexpr MediaTime kBetweenPictures = FromMilliseconds(30);
	constexpr MediaTime kLongestWait = FromMilliseconds(700);  // for the cut; after that it is given up

	// If the next picture takes its time, the glitch eases off a little until the cut.
	constexpr int kFullMs = 60;         // so long it stays at its strongest
	constexpr double kEaseOffMs = 220;
	constexpr float kEaseOff = 0.45f;

	constexpr int kLongestFallPercent = 180;  // of glitchFallMs
	constexpr float kFallCurve = 1.4f;
	constexpr MediaTime kAfterVoice = FromMilliseconds(50);  // it ends this long after his voice has started

	constexpr double kRollSpeed = 8.8;     // pictures that run through in the first second
	constexpr double kRollGainsSpeed = 1.6;
	constexpr float kLeastRollOut = 0.3f;  // of a picture, after the cut
	constexpr double kRollOutPart = 0.8;   // of the time in which the glitch calms down

	const char* const kNames[TornPicture::kKinds] = {"slips", "rolls", "drowns in static"};
}

void JumpGlitch::Begin(MediaTime now)
{
	firstStrength_ = Running() ? Strength(now) : 0;
	beganAt_ = now;
	cutAt_ = 0;
	drawnAt_ = 0;
	rolledAtCut_ = 0;
	kind_ = static_cast<TornPicture::Kind>(kinds_.Draw((1 << TornPicture::kKinds) - 1));
	Log("player: a jump: the picture %s", kNames[kind_]);
	if (!onSound_ || (heardAt_ && now - heardAt_ <= kBetweenSounds))
		return;
	heardAt_ = now;
	onSound_();
}

void JumpGlitch::CutDone(MediaTime now, MediaTime voiceAt)
{
	cutAt_ = now;
	const MediaTime shortest = FromMilliseconds(tuning_.glitchFallMs);
	const MediaTime longest = shortest * kLongestFallPercent / 100;
	fallLength_ = std::clamp(voiceAt ? voiceAt + kAfterVoice - now : 0, shortest, longest);
}

void JumpGlitch::Stop()
{
	beganAt_ = 0;
	cutAt_ = 0;
}

bool JumpGlitch::HidesCut(MediaTime now) const
{
	return now >= beganAt_ + FromMilliseconds(tuning_.glitchRiseMs);
}

bool JumpGlitch::Draw(MediaTime now, const PixelBuffer& clean, int width, int height, bool changed)
{
	if (!cutAt_ && now - beganAt_ > kLongestWait)  // nothing came after all
	{
		cutAt_ = now;
		fallLength_ = FromMilliseconds(tuning_.glitchFallMs);
	}
	if (cutAt_ && now >= cutAt_ + fallLength_)
	{
		Stop();
		return true;
	}
	if (clean.empty() || clean.size() != static_cast<size_t>(width) * height * kBytesPerPixel)
		return changed;
	if (drawnAt_ && now - drawnAt_ < kBetweenPictures)
		return false;
	drawnAt_ = now;
	const float rolled = RolledSoFar(now);
	drawing_.Draw(clean, torn_, width, height, kind_, Strength(now), kind_ == TornPicture::kRolls ? rolled : 0);
	return true;
}

// 0 to 1.
float JumpGlitch::Strength(MediaTime now) const
{
	if (cutAt_)
	{
		const double left = std::clamp(1 - static_cast<double>(now - cutAt_) / fallLength_, 0.0, 1.0);
		return powf(static_cast<float>(left), kFallCurve);
	}
	const float grown = Ease(static_cast<double>(now - beganAt_) / FromMilliseconds(tuning_.glitchRiseMs));
	const float easedOff = Ease((ToMilliseconds(now - beganAt_) - tuning_.glitchRiseMs - kFullMs) / kEaseOffMs);
	return (firstStrength_ + (1 - firstStrength_) * grown) * (1 - kEaseOff * easedOff);
}

// How often the picture has run through: faster and faster, and after the cut it comes to a halt where it began.
float JumpGlitch::RolledSoFar(MediaTime now)
{
	if (!cutAt_)
	{
		rolledAtCut_ = static_cast<float>(kRollSpeed * pow(ToSeconds(now - beganAt_), kRollGainsSpeed));
		return rolledAtCut_;
	}
	const double time = static_cast<double>(now - cutAt_) / (fallLength_ * kRollOutPart);
	const float left = 1 - static_cast<float>(std::clamp(time, 0.0, 1.0));
	const float end = ceilf(rolledAtCut_ + kLeastRollOut);
	return rolledAtCut_ + (end - rolledAtCut_) * (1 - left * left);
}

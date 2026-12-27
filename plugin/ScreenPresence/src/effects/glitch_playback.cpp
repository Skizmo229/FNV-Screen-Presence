// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See glitch_playback.h.
#include "glitch_playback.h"

#include "../settings/config.h"
#include "../util/random.h"
#include "glitch_shapes.h"

#include <algorithm>

namespace
{
	constexpr uint32_t kAllShapes = (1u << kGlitchShapes) - 1;

	// However strong the glitches are set, at least this much of the picture's width and height is seen.
	constexpr float kLeastSeen = 0.3f;

	float Strength()
	{
		return g_config.glitchStrength / 100.0f;
	}

	// The time in a glitch that began at that moment, as if it had its usual length.
	double TimeIn(double began, double now)
	{
		return (now - began) / (g_config.glitchLength / 100.0);
	}

	// A width or height, so many times as far from its usual one.
	float Exaggerated(float seen, float strength)
	{
		return std::max(kLeastSeen, 1 + (seen - 1) * strength);
	}
}

void GlitchPlayback::StartRoll(double now)
{
	rollShape_ = rollShapes_.Draw(kAllShapes);
	rollBegan_ = now;
	rollDirection_ = RandomBetween(0, 1) < 0.5 ? -1.0f : 1.0f;
}

void GlitchPlayback::StartLightDrop(double now)
{
	lightShape_ = lightShapes_.Draw(kAllShapes);
	lightBegan_ = now;
}

void GlitchPlayback::Stop()
{
	rollBegan_ = kLongAgo;
	lightBegan_ = kLongAgo;
}

engine::Placement GlitchPlayback::PlacementAt(double now) const
{
	engine::Placement placement;
	if (!RollAt(rollShape_, TimeIn(rollBegan_, now), placement))
		return placement;
	placement.v *= rollDirection_;
	placement.wide = Exaggerated(placement.wide, Strength());
	placement.high = Exaggerated(placement.high, Strength());
	return placement;
}

float GlitchPlayback::LightAt(double now) const
{
	return std::max(0.0f, 1 - MissingLightAt(lightShape_, TimeIn(lightBegan_, now)) * Strength());
}

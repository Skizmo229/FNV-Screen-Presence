// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See glitch_shapes.h. All of the numbers were chosen by eye.
#include "glitch_shapes.h"

#include "../engine/game_data.h"

#include <algorithm>

namespace
{
	// How the picture lies at one moment of a roll. Between two of them it moves evenly.
	struct RollKey
	{
		float seconds;
		float run;     // how far it has run down, in heights of the picture; at every whole number it is where it began
		float width;   // how much of its width is seen: with more than 1 it is squeezed, and begins anew beside itself
		float height;  // the same for its height
	};

	constexpr RollKey kRunsThrough[] = {
		{0, 0, 1, 1},
		{0.08f, 0.2f, 0.92f, 1.7f},
		{0.2f, 0.6f, 1.4f, 1},
		{0.34f, 1.5f, 1.3f, 1.5f},
		{0.5f, 2.6f, 1, 0.8f},
		{0.62f, 3.05f, 1, 1.5f},
		{0.74f, 3, 1, 1},
	};
	constexpr RollKey kGrowsThenFalls[] = {
		{0, 0, 1, 1},
		{0.75f, 0.02f, 0.97f, 1.25f},
		{0.9f, 0.42f, 1, 1.32f},
		{1.02f, 0.2f, 1, 0.8f},
		{1.16f, -0.62f, 1, 1.05f},
		{1.34f, -1, 1, 1},
	};
	constexpr RollKey kIsSqueezedThenJumps[] = {
		{0, 0, 1, 1},
		{0.06f, 0, 1.5f, 0.62f},
		{0.2f, 0.06f, 1.5f, 0.9f},
		{0.32f, 0.55f, 1, 1.35f},
		{0.5f, 1, 1, 1},
		{0.66f, 1, 1.12f, 0.9f},
		{0.74f, 1, 1, 1},
	};
	constexpr engine::ListOf<RollKey> kRolls[kGlitchShapes] = {kRunsThrough, kGrowsThenFalls, kIsSqueezedThenJumps};

	// The light is weaker for a moment, all at once.
	struct LightDrop
	{
		float from;     // seconds
		float to;
		float missing;  // so much of the light
	};

	constexpr LightDrop kLightDrops[kGlitchShapes][4] = {
		{{0, 0.09f, 0.31f}, {0.2f, 0.26f, 0.2f}, {0.34f, 0.46f, 0.3f}, {0.62f, 0.7f, 0.24f}},
		{{0, 0.05f, 0.2f}, {0.09f, 0.25f, 0.34f}, {0.5f, 0.55f, 0.22f}, {0.6f, 0.66f, 0.3f}},
		{{0, 0.12f, 0.28f}, {0.3f, 0.36f, 0.34f}, {0.4f, 0.44f, 0.18f}, {0.48f, 0.62f, 0.33f}},
	};
}

bool RollAt(int shape, double seconds, engine::Placement& placement)
{
	const engine::ListOf<RollKey>& keys = kRolls[shape];
	const RollKey* last = keys.end() - 1;
	if (!(seconds >= 0 && seconds < last->seconds))
		return false;
	const RollKey* next = keys.begin() + 1;
	while (next < last && seconds > next->seconds)
		++next;
	const RollKey* before = next - 1;
	const float span = next->seconds - before->seconds;
	const float share = static_cast<float>(std::clamp((seconds - before->seconds) / span, 0.0, 1.0));
	const auto between = [=](float RollKey::*value) {
		return before->*value + (next->*value - before->*value) * share;
	};
	placement = engine::Placement{};
	placement.v = between(&RollKey::run);
	placement.wide = between(&RollKey::width);
	placement.high = between(&RollKey::height);
	return true;
}

float MissingLightAt(int shape, double seconds)
{
	for (const LightDrop& drop : kLightDrops[shape])
		if (seconds >= drop.from && seconds < drop.to)
			return drop.missing;
	return 0;
}

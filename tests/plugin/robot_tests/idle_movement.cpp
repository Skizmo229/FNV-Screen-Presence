// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See idle_movement.h.
#include "idle_movement.h"

#include "engine/game_data.h"

#include <cmath>

namespace
{
	struct LightDrop
	{
		double begin;
		double end;
		double share;  // of the usual light that is left
	};
	constexpr LightDrop kLightDrops[] = {
		{4.0, 4.1, 0.69}, {5.9, 5.95, 0.77}, {9.83, 9.87, 0.8}, {9.9, 10.0, 0.78}, {10.4, 10.5, 0.71},
		{12.55, 12.6, 0.8},
	};

	bool IsBetween(double seconds, double begin, double end)
	{
		return seconds >= begin && seconds < end;
	}
}

engine::Placement idle_movement::PlaceAt(double seconds)
{
	engine::Placement place;
	if (IsBetween(seconds, 2.05, 2.75))
	{
		place.v = static_cast<float>(0.6 - 0.5 * sin(seconds * 9));
		place.high = 0.7f;
	}
	if (IsBetween(seconds, 8.68, 8.86))
		place.wide = 1.5f;
	if (IsBetween(seconds, 9.0, 10.45))
	{
		place.v = static_cast<float>(0.3 * (seconds - 9));
		place.high = static_cast<float>(1 + 0.2 * (seconds - 9));
	}
	if (IsBetween(seconds, 10.45, kSeconds))
		place.high = 0.98f;
	return place;
}

float idle_movement::LightAt(double seconds)
{
	double light = engine::kRobotGlassLight * (1 + 0.1 * sin(seconds * 23));  // it is never quite still
	for (const LightDrop& drop : kLightDrops)
	{
		if (IsBetween(seconds, drop.begin, drop.end))
			light *= drop.share;
	}
	return static_cast<float>(light);
}

const std::vector<double>& idle_movement::CrackleTimes()
{
	static const std::vector<double> times = {1.97, 8.7, 9.87};
	return times;
}

bool idle_movement::IsAway(const engine::Placement& place, double tolerance)
{
	return fabs(place.u) > tolerance || fabs(place.v) > tolerance || fabs(place.turn) > tolerance ||
	       fabs(place.wide - 1) > tolerance || fabs(place.high - 1) > tolerance;
}

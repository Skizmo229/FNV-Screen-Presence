// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See nearest_robot.h.
#include "nearest_robot.h"

#include "../engine/player_view.h"
#include "../settings/config.h"

namespace
{
	// Another robot has to be nearer by this share, so that it doesn't go to and fro between two of them.
	constexpr float kStaysNearest = 0.85f;
}

NearestRobot g_nearestRobot;

void NearestRobot::BeginFrame()
{
	nearest_ = next_;
	next_ = 0;
	nextDistance_ = kFarthest;
}

void NearestRobot::Offer(uint32_t robot, float distance)
{
	if (robot == nearest_)
		distance *= kStaysNearest;
	if (distance < 0 || distance >= nextDistance_)
		return;
	nextDistance_ = distance;
	next_ = robot;
}

crt_glass::View NearestRobot::ViewOf(uint32_t robot, const void* ref) const
{
	if (!g_config.glassFollows || !robot || robot != nearest_)
		return {};
	crt_glass::View view;
	const bool isKnown = engine::GlassAngles(ref, false, view.fromRight, view.fromAbove);
	return isKnown ? view : crt_glass::View{};
}

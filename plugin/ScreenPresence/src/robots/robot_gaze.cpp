// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See robot_gaze.h. Every limit has a second value for the way back, so that the eyes don't go to and fro when the
// player stands right at it. Angles are in degrees.
//
// What is to the robot's right is to the left of its picture, so a positive angle is a negative side of a Gaze.
#include "robot_gaze.h"

#include "../settings/config.h"
#include "../util/random.h"

#include <cmath>
#include <cstdlib>
#include <iterator>

namespace
{
	struct Limit
	{
		float begin;  // to begin with it, that much is needed
		float stay;   // and to go on, only this much
	};

	// ---- its body
	constexpr Limit kTurnedFrom = {6, 3};
	constexpr double kEvenedOut = 0.6;     // so much of a new speed counts at once
	constexpr double kTurnsAway = 14;      // degrees a second
	constexpr double kTurnsBack = -22;
	constexpr Range kRoamsFor = {0.6, 1.4};

	// ---- the player
	constexpr Limit kSeesUpTo = {1300, 1500};
	constexpr Limit kSeesAside = {100, 115};
	constexpr float kSideFrom[face::kFarthestSide] = {10, 24, 42};  // where the eyes go one more step to the side
	constexpr float kSideStays = 4;                                 // so much earlier they come back
	constexpr Limit kLooksUpFrom = {25, 20};
	constexpr Limit kLooksDownFrom = {-22, -17};

	float LimitFor(const Limit& limit, bool isAlready)
	{
		return isAlready ? limit.stay : limit.begin;
	}
}

face::Gaze RobotGaze::Next(const engine::PlayerView& view, double passed, bool fights, double now)
{
	const double speed = engine::NormalizeDegrees(static_cast<float>(view.aside - turn_)) / passed;
	turn_ = view.aside;
	turnSpeed_ += (speed - turnSpeed_) * kEvenedOut;
	if (!g_config.eyesFollow)
		return {};
	isTurned_ = IsTurned(fights);
	if (isTurned_)
		return LookAlong(now);
	follows_ = CanSee(view);
	if (follows_)
		return LookAtPlayer(view);
	side_ = 0;
	up_ = 0;
	return {};
}

bool RobotGaze::IsTurned(bool fights)
{
	return !fights && fabs(turn_) > LimitFor(kTurnedFrom, isTurned_);
}

// Its body looks around: the eyes go first, stay over there, and lead the way back.
face::Gaze RobotGaze::LookAlong(double now)
{
	const double speedAway = turn_ > 0 ? turnSpeed_ : -turnSpeed_;
	if (now >= roamAt_)
	{
		roamingSide_ = 1 + static_cast<int>(RandomIndex(face::kFarthestSide));
		roamAt_ = now + RandomBetween(kRoamsFor);
	}
	int side = roamingSide_;
	if (speedAway > kTurnsAway)
		side = face::kFarthestSide;
	else if (speedAway < kTurnsBack)
		side = 0;
	face::Gaze gaze;
	gaze.aside = true;
	gaze.side = turn_ > 0 ? -side : side;
	return gaze;
}

bool RobotGaze::CanSee(const engine::PlayerView& view)
{
	return view.distance < LimitFor(kSeesUpTo, follows_) && fabs(view.yaw) < LimitFor(kSeesAside, follows_);
}

face::Gaze RobotGaze::LookAtPlayer(const engine::PlayerView& view)
{
	int side = 0;
	for (int i = 0; i < static_cast<int>(std::size(kSideFrom)); ++i)
	{
		const bool isThere = abs(side_) > i;
		if (fabs(view.yaw) > kSideFrom[i] - (isThere ? kSideStays : 0))
			++side;
	}
	side_ = view.yaw > 0 ? -side : side;
	if (view.up > LimitFor(kLooksUpFrom, up_ > 0))
		up_ = 1;
	else
		up_ = view.up < LimitFor(kLooksDownFrom, up_ < 0) ? -1 : 0;
	face::Gaze gaze;
	gaze.follows = true;
	gaze.side = side_;
	gaze.up = up_;
	return gaze;
}

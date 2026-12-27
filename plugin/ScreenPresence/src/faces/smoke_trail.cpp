// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See smoke_trail.h.
#include "smoke_trail.h"

#include "face_file.h"

#include <algorithm>
#include <cmath>

namespace face
{
namespace
{
	constexpr double kLagSeconds = 0.5;      // the trail needs about so long to come after the cigarette
	constexpr double kShortestStep = 0.001;  // seconds: two drawings at the same time leave one point
}

Point SmokeStart(const FaceFile& face, const Pose& pose)
{
	const Point lips = face.cigaretteHold;
	const Point end = face.cigaretteEnd;
	const CigaretteRest& rest = face.rests[pose.expression.mouth];
	const int angle = pose.hanging.cigaretteDegrees;
	// Victor's cigarette points to the right, the soldier's cigar to the left
	const Point fromLips = Turned({end.x - lips.x, end.y - lips.y}, face.kind == FaceKind::kArmy ? -angle : angle);
	const Point upright = {fromLips.x + lips.x + rest.right - face.leanPoint.x,
	                       fromLips.y + lips.y + rest.down - face.leanPoint.y};
	const Point leaning = Turned(upright, pose.head.leanDegrees);
	return {leaning.x + face.leanPoint.x + pose.head.right, leaning.y + face.leanPoint.y + pose.head.down};
}

Point PlaceOnTrail(const std::vector<TrailPoint>& trail, double time)
{
	if (time <= trail.front().time)
		return trail.front().place;
	for (size_t i = trail.size() - 1; i > 0; --i)
	{
		const TrailPoint& before = trail[i - 1];
		const TrailPoint& after = trail[i];
		if (time < before.time)
			continue;
		const double part = (std::min)(1.0, (time - before.time) / (after.time - before.time));
		return {before.place.x + (after.place.x - before.place.x) * part,
		        before.place.y + (after.place.y - before.place.y) * part};
	}
	return trail.back().place;
}

void SmokeTrail::Follow(Point place, double time, double secondsPassed, bool starts)
{
	if (starts)
	{
		points_.clear();
	}
	else
	{
		const Point last = points_.back().place;
		const double part = 1 - exp(-secondsPassed / kLagSeconds);
		place = {last.x + (place.x - last.x) * part, last.y + (place.y - last.y) * part};
	}
	if (starts || secondsPassed > kShortestStep)
		points_.push_back({time, place});
	while (points_.size() > 2 && points_[1].time < time - kLongestSmokeSeconds)
		points_.erase(points_.begin());
}
}

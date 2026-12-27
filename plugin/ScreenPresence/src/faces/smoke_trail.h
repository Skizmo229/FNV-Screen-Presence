// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Where smoke comes from. The end of a cigarette moves with the head, and the smoke that left it a second ago started
// from where it was then: so the acting keeps a trail of the places where that end has been, and the drawing of the
// smoke (drawing/smoke_drawing.h) reads it.
#pragma once

#include "geometry.h"
#include "pose.h"

#include <vector>

namespace face
{
struct FaceFile;

constexpr double kLongestSmokeSeconds = 3.4;  // how long a bit of smoke can be seen, of the smoke that lasts longest

// Where the end of his cigarette or cigar is in the picture, or his mug. It goes by the mouth, the head and the angle
// of the cigarette in this pose.
Point SmokeStart(const FaceFile& face, const Pose& pose);

// Where the smoke that is so old started. trail: not empty.
Point PlaceOnTrail(const std::vector<TrailPoint>& trail, double time);

// The trail that one face leaves while it moves.
class SmokeTrail
{
public:
	// The end of the cigarette is here now. The trail follows it softly. starts: forget what was before; secondsPassed:
	// since the last drawing.
	void Follow(Point place, double time, double secondsPassed, bool starts);

	const std::vector<TrailPoint>& Points() const { return points_; }

private:
	std::vector<TrailPoint> points_;  // the oldest first
};
}

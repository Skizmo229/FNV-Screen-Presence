// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The little mathematics that drawing and acting share: places in the picture, turning them, and values that follow a
// table.
#pragma once

#include <cstddef>

namespace face
{
constexpr double kPi = 3.14159265358979323846;

// A place in the picture: to the right and down from its upper left corner, in points.
struct Point
{
	double x;
	double y;
};

// The point turned around (0, 0), clockwise in the picture.
Point Turned(Point point, double degrees);

struct CurvePoint
{
	double at;
	double value;
};

// A value that follows a table: straight lines between its points, and the first and last value beyond them.
class Curve
{
public:
	// points: in the order of their `at`; they have to live as long as the curve.
	template <size_t kCount>
	constexpr Curve(const CurvePoint (&points)[kCount]) :
		points_(points), count_(kCount)
	{
	}

	double ValueAt(double at) const;

private:
	const CurvePoint* points_;
	size_t count_;
};
}

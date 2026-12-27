// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See geometry.h.
#include "geometry.h"

#include <cmath>

namespace face
{
Point Turned(Point point, double degrees)
{
	const double cosine = cos(degrees * kPi / 180);
	const double sine = sin(degrees * kPi / 180);
	return {point.x * cosine - point.y * sine, point.x * sine + point.y * cosine};
}

double Curve::ValueAt(double at) const
{
	if (at <= points_[0].at)
		return points_[0].value;
	for (size_t i = 1; i < count_; ++i)
	{
		const CurvePoint& before = points_[i - 1];
		const CurvePoint& after = points_[i];
		if (at <= after.at)
			return before.value + (after.value - before.value) * (at - before.at) / (after.at - before.at);
	}
	return points_[count_ - 1].value;
}
}

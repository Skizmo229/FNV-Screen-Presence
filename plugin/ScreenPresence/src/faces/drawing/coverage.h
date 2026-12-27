// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Draws a shape or a line with soft edges, as numbers that say how much of each point of the picture it covers. The
// smoke is made of these, because it is the one thing whose shape isn't known beforehand.
#pragma once

#include "../geometry.h"

#include <vector>

namespace face
{
// A part of the picture, in points.
struct PictureArea
{
	int left = 0;
	int top = 0;
	int width = 0;
	int height = 0;
};

class Coverage
{
public:
	// Nothing is covered at first.
	explicit Coverage(const PictureArea& area);

	// Covers what is inside a closed outline, instead of what was covered before.
	void Fill(const std::vector<Point>& outline);

	// Makes the edges a little softer.
	void Soften();

	// Covers a line from a to b as well. radius: half its width.
	void Stroke(Point a, Point b, double radius);

	// Row by row, from 0 (not covered) to 1.
	const std::vector<float>& Values() const { return values_; }

private:
	PictureArea area_;
	std::vector<float> values_;
};
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See coverage.h.
#include "coverage.h"

#include <algorithm>
#include <cmath>

namespace face
{
namespace
{
	// How much of a point and of its neighbours goes into it when edges are made softer: together 1.
	constexpr float kItself = 0.9192f;
	constexpr float kNeighbour = 0.0404f;

	float SoftenedInRow(const float* point)
	{
		return kNeighbour * (point[-1] + point[1]) + kItself * point[0];
	}
}

Coverage::Coverage(const PictureArea& area) :
	area_(area), values_(static_cast<size_t>(area.width) * area.height)
{
}

// Goes through each row on a few lines, one below the other. On each it finds where the outline crosses it: what lies
// between the first and the second crossing is inside, and so on.
void Coverage::Fill(const std::vector<Point>& outline)
{
	constexpr int kLinesPerRow = 4;
	const int width = area_.width;
	std::fill(values_.begin(), values_.end(), 0.0f);
	std::vector<double> crossings;
	for (int line = 0; line < area_.height * kLinesPerRow; ++line)
	{
		const double y = area_.top - 0.5 + (line + 0.5) / kLinesPerRow;
		crossings.clear();
		for (size_t i = 0; i < outline.size(); ++i)
		{
			const Point a = outline[i];
			const Point b = outline[(i + 1) % outline.size()];
			if ((a.y <= y) != (b.y <= y))
				crossings.push_back(a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y) - area_.left + 0.5);
		}
		std::sort(crossings.begin(), crossings.end());
		float* row = &values_[static_cast<size_t>(line / kLinesPerRow) * width];
		for (size_t i = 0; i + 1 < crossings.size(); i += 2)
		{
			const double from = std::clamp(crossings[i], 0.0, static_cast<double>(width));
			const double to = std::clamp(crossings[i + 1], 0.0, static_cast<double>(width));
			for (int x = static_cast<int>(from); x < width && x < to; ++x)
			{
				const double covered = (std::min)(to, x + 1.0) - (std::max)(from, static_cast<double>(x));
				row[x] += static_cast<float>(covered / kLinesPerRow);
			}
		}
	}
}

// Each point gets a little of its eight neighbours.
void Coverage::Soften()
{
	const std::vector<float> before = values_;
	const int width = area_.width;
	for (int y = 1; y + 1 < area_.height; ++y)
		for (int x = 1; x + 1 < width; ++x)
		{
			const size_t i = static_cast<size_t>(y) * width + x;
			const float* point = &before[i];
			const float neighbours = SoftenedInRow(point - width) + SoftenedInRow(point + width);
			values_[i] = kNeighbour * neighbours + kItself * SoftenedInRow(point);
		}
}

void Coverage::Stroke(Point a, Point b, double radius)
{
	const double dx = b.x - a.x;
	const double dy = b.y - a.y;
	const double squaredLength = dx * dx + dy * dy + 1e-12;
	const int right = area_.left + area_.width - 1;
	const int bottom = area_.top + area_.height - 1;
	const int firstX = (std::max)(area_.left, static_cast<int>(floor((std::min)(a.x, b.x) - radius - 1)));
	const int lastX = (std::min)(right, static_cast<int>(ceil((std::max)(a.x, b.x) + radius + 1)));
	const int firstY = (std::max)(area_.top, static_cast<int>(floor((std::min)(a.y, b.y) - radius - 1)));
	const int lastY = (std::min)(bottom, static_cast<int>(ceil((std::max)(a.y, b.y) + radius + 1)));
	for (int y = firstY; y <= lastY; ++y)
		for (int x = firstX; x <= lastX; ++x)
		{
			// the nearest place on the line: at its start (0), its end (1) or between them
			const double nearest = std::clamp(((x - a.x) * dx + (y - a.y) * dy) / squaredLength, 0.0, 1.0);
			const double distance = hypot(x - a.x - nearest * dx, y - a.y - nearest * dy);
			const float covered = static_cast<float>(std::clamp(radius + 0.5 - distance, 0.0, 1.0));
			float& value = values_[static_cast<size_t>(y - area_.top) * area_.width + (x - area_.left)];
			value = (std::max)(value, covered);
		}
}
}

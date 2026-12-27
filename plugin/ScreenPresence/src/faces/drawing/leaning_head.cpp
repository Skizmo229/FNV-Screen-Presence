// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See leaning_head.h. It goes along each row of the picture, and so along a slanted line through the upright head, in
// even steps, and mixes each point from the four around that place.
#include "leaning_head.h"

#include <algorithm>
#include <cmath>

namespace face
{
namespace
{
	// Victor's neck: the part of the upright head to the left of and below a slanted line, measured in his drawing.
	bool IsNeck(int x, int y)
	{
		return x < 444 && y > 562 + (x - 412) * 7 / 29;
	}
}

LeaningHead::LeaningHead(const Canvas& upright, Point leanPoint, const Head& head) :
	upright_(upright), leanPoint_(leanPoint), head_(head), cosine_(cos(head.leanDegrees * kPi / 180)),
	sine_(sin(head.leanDegrees * kPi / 180))
{
}

// isHidden(x, column, line): whether something is in front of the head at x of this row, where the point at that column
// and line of the upright head would be.
template <class IsHidden>
void LeaningHead::LayOver(uint16_t* row, int y, IsHidden isHidden) const
{
	const PointMixer& mixer = PointMixer::Shared();
	const int width = upright_.Width();
	const int height = upright_.Height();
	const int stride = upright_.Stride();
	const uint16_t* const points = upright_.Points();
	// where the first point of the row is in the upright head
	const double below = y - leanPoint_.y;
	const double startU = leanPoint_.x - leanPoint_.x * cosine_ + below * sine_ - head_.right - upright_.X();
	const double startV = leanPoint_.y + below * cosine_ + leanPoint_.x * sine_ - head_.down - upright_.Y();
	const int first = (std::max)(0, static_cast<int>(ceil(-startU / cosine_)));
	const int last = (std::min)(kPictureSize - 1, static_cast<int>(floor((width - 2 - startU) / cosine_)));
	const int stepU = static_cast<int>(cosine_ * kFractionOne);
	const int stepV = static_cast<int>(-sine_ * kFractionOne);
	int u = static_cast<int>((startU + first * cosine_) * kFractionOne);
	int v = static_cast<int>(floor((startV - first * sine_) * kFractionOne));
	for (int x = first; x <= last; ++x, u += stepU, v += stepV)
	{
		const int column = u >> kFractionBits;
		const int line = v >> kFractionBits;
		if (static_cast<unsigned>(column) >= static_cast<unsigned>(width - 1) ||
		    static_cast<unsigned>(line) >= static_cast<unsigned>(height - 1))
			continue;
		if (isHidden(x, column, line))
			continue;
		const uint16_t* point = points + static_cast<size_t>(line) * stride + column * kNumbersPerPoint;
		if (!CoversAny(point, stride))
			continue;
		const uint32_t mixed = mixer.Mix(point, stride, u, v);
		row[x] = static_cast<uint16_t>((mixed & 0xFFFF) + (row[x] * (kOpaque - (mixed >> 16)) >> 16));
	}
}

void LeaningHead::LayOverRow(uint16_t* row, int y) const
{
	LayOver(row, y, [](int, int, int) { return false; });
}

void LeaningHead::LayOverNeckerchief(uint16_t* row, int y, const uint16_t* neckerchief) const
{
	const int left = upright_.X();
	const int top = upright_.Y();
	LayOver(row, y, [=](int x, int column, int line) {
		const bool isNeckerchiefThere = neckerchief[x * kNumbersPerPoint + 1] != 0;
		return !isNeckerchiefThere || IsNeck(column + left, line + top);
	});
}
}

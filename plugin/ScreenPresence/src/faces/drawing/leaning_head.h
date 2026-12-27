// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Puts the finished, upright head into the picture, leaning and moved as a pose says. It goes row by row, because the
// picture is made row by row: the wall, the head, the neckerchief, the smoke.
#pragma once

#include "../geometry.h"
#include "../pose.h"
#include "sprite_painting.h"

#include <cstdint>

namespace face
{
class LeaningHead
{
public:
	// upright: the head; it has to live as long as this. leanPoint: the head turns around this place of the picture.
	LeaningHead(const Canvas& upright, Point leanPoint, const Head& head);

	// Lays his head over row y of the picture.
	void LayOverRow(uint16_t* row, int y) const;

	// The same once more for a row with a neckerchief in it: that goes around his neck but under his jaw, so everything
	// but his neck is laid over it again. neckerchief: that row of it.
	void LayOverNeckerchief(uint16_t* row, int y, const uint16_t* neckerchief) const;

private:
	template <class IsHidden>
	void LayOver(uint16_t* row, int y, IsHidden isHidden) const;

	const Canvas& upright_;
	Point leanPoint_;
	Head head_;
	double cosine_;
	double sine_;
};
}

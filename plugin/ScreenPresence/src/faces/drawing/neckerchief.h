// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Victor's neckerchief, which sways in a light wind and with his movements. The two ends of its knot turn around the
// knot, more towards their tips; its front hangs from his neck. It is drawn row by row, straight into the picture: it
// stays where it is while his head leans.
#pragma once

#include "../geometry.h"
#include "../pose.h"
#include "sprite_painting.h"

#include <cstdint>

namespace face
{
class Neckerchief
{
public:
	// sprite: as it hangs without wind; empty for a face that has none.
	void Use(const Sprite& sprite) { sprite_ = sprite; }

	// How it hangs in this pose.
	void Hang(const Pose& pose);

	// Whether any of it can be in that row of the picture.
	bool Touches(int y) const;

	// That row of it, as wide as the picture: brightness and cover. Valid until the next call.
	const uint16_t* Row(int y);

private:
	static constexpr int kKnotX = 410;  // the ends are to the left of this

	// The two ends of the knot in one column: where the border between them is and how soft, and how far each is
	// turned.
	struct KnotEnds
	{
		float middle;
		float sharpness;
		float upperTurn;
		float lowerTurn;
	};

	Sprite sprite_;
	double time_ = 0;
	double wind_ = 1;       // how strong
	double frontPush_ = 0;  // by his own movements
	KnotEnds ends_[kKnotX];
	uint16_t row_[kPictureSize * kNumbersPerPoint];
};
}

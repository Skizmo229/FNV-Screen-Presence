// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// How a picture is seen at a moment: from where the player looks at the glass, how the picture rolls behind it, and
// how broken the glass is. A picture that rolls does it behind the glass, which stays where it is, with its edge, its
// shade, its light and its cracks.
#pragma once

#include "cracks.h"

#include <cstdint>

namespace crt_glass
{
	// How a picture rolls, in the terms of the game's own texture transforms. Over its edge it begins anew.
	struct Roll
	{
		float runAcross = 0;      // how far it has run; 1 = once through, and back where it began
		float runDown = 0;
		float visibleWidth = 1;   // how much of it is seen; 2 = twice side by side, half as large
		float visibleHeight = 1;

		bool operator==(const Roll& other) const;

		// Whether the picture looks any different with it.
		bool ChangesPicture() const;
	};

	struct View
	{
		float fromRight = 0;  // where the player is, as they see it: 0 = in front of it, 1 = 45 degrees to the right
		float fromAbove = 0;  // 1 = 45 degrees above it
		Roll roll;
		CrackLook cracks;     // only on a robot's screen

		// Whether the player stands so near to that place that the picture would hardly be another one.
		bool IsNear(const View& other) const;
	};

	// Draws the picture as it rolls. Both are BGRX, width x height points, and not the same memory. Any thread.
	void RollPicture(const uint8_t* picture, uint8_t* result, int width, int height, const Roll& roll);
}

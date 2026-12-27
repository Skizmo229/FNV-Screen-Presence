// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The curved glass of the game's televisions: where it lies on the picture, how round it is, and how strongly it is
// shown. In the game's models the glass is curved, but the picture on it glows evenly right up to the frame, so from
// the front nobody sees the curve. The files in this folder draw it into the picture: lens.h bends and shades a
// picture, behind_glass.h does so as the settings say, glass_worker.h does it on a thread of its own, and
// view_follower.h decides from where the glass is seen. Nothing in this folder knows the game.
#pragma once

namespace crt_glass
{
	enum Kind
	{
		kRobotScreen,  // the screen of a Securitron
		kBigScreen,    // the big ones on the walls of the penthouse
		kKinds,
	};

	// The outline is |x|^roundness + |y|^roundness = 1, with x and y counted from the middle to the edge of the glass.
	struct Shape
	{
		float middleX;        // as parts of the picture's width and height, measured in the game's models
		float middleY;
		float halfWidth;
		float halfHeight;
		float roundness;      // 2 is an ellipse; the larger, the closer to a rectangle
		float rimWidth;       // of the shining rim, as a part of the way from the middle to the edge
		float rimBrightness;  // at most, 0 to 255; low for the robots, because the game makes their screens lighter
		float fullShineAt;    // the rim shines fully when the picture is this bright on average, 0 to 255
	};

	const Shape& ShapeOf(Kind kind);

	// How strongly the glass is shown, in percent of the usual; 0 = not at all. LoadConfig() sets it from the settings;
	// any thread may read it.
	int StrengthPercent(Kind kind);
	void SetStrengthPercent(Kind kind, int percent);
}

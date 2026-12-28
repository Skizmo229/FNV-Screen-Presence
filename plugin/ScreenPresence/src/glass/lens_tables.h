// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What a lens (lens.h) has to know about every point of a picture: which point of the picture is seen there, how much
// of its light is left, and where the rim of the glass shines. It depends on the size of the picture and on the glass,
// not on what the picture shows or from where it is seen, so it's worked out once.
#pragma once

#include "glass_shape.h"

#include <cstdint>
#include <vector>

namespace crt_glass
{
	// Drawing takes four points of two rows at once: where it begins to read has to be this far from the end.
	constexpr int kPointsReadAcross = 4;
	constexpr int kRowsRead = 2;

	// A place between two points of a picture is kept in 1/32 of the way from one to the next.
	constexpr int kStepBits = 5;
	constexpr int kSteps = 1 << kStepBits;

	// A place in a picture, in such steps.
	struct Source
	{
		uint16_t x;
		uint16_t y;
	};

	constexpr int kMostPoints = 65536 / kSteps;  // the width and height of a picture for which a Source is enough

	constexpr int kFullFacing = 127;

	struct RimPoint
	{
		uint32_t index;      // which point of the picture, row by row
		uint8_t brightness;  // how light it can get
		int8_t facingRight;  // which way the glass faces there: a direction that is kFullFacing long
		int8_t facingDown;
	};

	struct LensTables
	{
		std::vector<Source> sources;      // of each pair of points side by side: where the first one comes from
		std::vector<uint8_t> glassLight;  // of each point: how much light the glass and the scan lines leave; 255 = all
		std::vector<uint8_t> border;      // of each point of the picture behind the glass: the same for its dark border
		std::vector<RimPoint> rim;
		std::vector<int> firstPair;       // of each row: the first pair of points that lies on the glass,
		std::vector<int> endPair;         // and the one after the last
		float gain = 1;                   // the picture is made so much lighter, because the scan lines take light from it
	};

	// So much lighter it gets at most.
	constexpr float kMostGain = 1.3f;

	// width is an even number, and neither it nor the height is above kMostPoints. Takes up to a few tenths of a second.
	LensTables MakeLensTables(int width, int height, Kind kind, const Look& look);
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See lens_tables.h. A "distance" here is how far out a point lies on the glass: 0 = the middle, 1 = the edge, the same
// all along the outline. "Strength" is 1 for the usual glass. The numbers were chosen by eye, in the game.
#include "lens_tables.h"

#include <algorithm>
#include <cmath>

namespace crt_glass
{
	namespace
	{
		// The picture bulges: its columns and rows bend outwards by this much at the middle of an edge.
		constexpr float kBend = 0.09f;

		// The whole glass gets a little darker outwards, up to a limit that only the corners reach.
		constexpr float kBulgeShade = 0.10f;
		constexpr float kBulgeShadeLimit = 1.7f;

		// Towards the edge it gets much darker: from where to where, how much, how much at most, how softly it begins.
		constexpr float kEdgeShadeFrom = 0.42f;
		constexpr float kEdgeShadeTo = 1.02f;
		constexpr float kEdgeShade = 0.62f;
		constexpr float kEdgeShadeLimit = 0.95f;
		constexpr float kEdgeShadeSoftness = 1.35f;

		// Nearer to the middle than this nothing depends on the distance, so it isn't worked out.
		constexpr float kDistanceMattersFrom = 0.4f;

		// The picture ends a little inside the frame: over this distance it gets this much darker.
		constexpr float kBorderFrom = 0.955f;
		constexpr float kBorderTo = 1;
		constexpr float kBorderShade = 0.93f;

		// Beyond this there's no glass, and everything is black.
		constexpr float kGlassEnd = 1.06f;

		// The rim of the glass: a sharp line of light, and a wide faint glow inside of it. The widths are parts of the
		// width of the rim in Shape.
		constexpr float kRimFrom = 0.7f;
		constexpr float kRimLine = 0.42f;
		constexpr float kRimLineAt = 0.962f;
		constexpr float kRimLineWidth = 0.30f;
		constexpr float kRimGlow = 0.10f;
		constexpr float kRimGlowAt = 0.90f;
		constexpr float kRimGlowWidth = 1.1f;
		constexpr float kRimGlowFullFrom = 0.88f;  // from kRimFrom to here the glow comes in softly
		constexpr float kRimStrengthLimit = 1.6f;
		constexpr float kRimInvisible = 0.004f;    // about one step of 255

		constexpr float kNotZero = 1e-9f;

		// Where a column or a row lies on the glass.
		struct Place
		{
			float at;        // 0 = the middle, 1 and -1 = the edges
			float distance;  // what it adds to the distance, before the root is taken
			float growth;    // how fast that grows from one point to the next, and to which side
		};

		Place PlaceOf(int point, int count, float middle, float half, float roundness)
		{
			Place place;
			place.at = ((point + 0.5f) / count - middle) / half;
			place.distance = powf(fabsf(place.at), roundness);
			place.growth = copysignf(powf(fabsf(place.at), roundness - 1), place.at) / (half * count);
			return place;
		}

		// 0 up to from, 1 beyond to, and a soft step between them.
		float SoftStep(float from, float to, float value)
		{
			const float part = std::clamp((value - from) / (to - from), 0.f, 1.f);
			return part * part * (3 - 2 * part);
		}

		// 1 at 0, and falling off softly to both sides.
		float Hill(float value)
		{
			return expf(-value * value);
		}

		uint16_t InSteps(float place, int last)
		{
			return static_cast<uint16_t>(std::clamp(place, 0.f, static_cast<float>(last)) * kSteps + 0.5f);
		}

		Source SourceOf(const Shape& shape, float strength, float x, float y, int width, int height)
		{
			const float bend = kBend * strength;
			const float bentX = x * (1 + bend * y * y);
			const float bentY = y * (1 + bend * x * x);
			return {InSteps((bentX * shape.halfWidth + shape.middleX) * width - 0.5f, width - kPointsReadAcross),
			        InSteps((bentY * shape.halfHeight + shape.middleY) * height - 0.5f, height - kRowsRead)};
		}

		uint8_t GlassLight(float strength, float x, float y, float distance)
		{
			float light = 1 - kBulgeShade * strength * (std::min)(kBulgeShadeLimit, x * x + y * y);
			if (distance > kEdgeShadeFrom)
				light *= 1 - (std::min)(kEdgeShadeLimit, kEdgeShade * strength) *
				                 powf(SoftStep(kEdgeShadeFrom, kEdgeShadeTo, distance), kEdgeShadeSoftness);
			return static_cast<uint8_t>(std::clamp(light * 255 + 0.5f, 0.f, 255.f));
		}

		uint8_t BorderLight(float strength, float distance)
		{
			const float dark = (std::min)(1.f, strength) * kBorderShade * SoftStep(kBorderFrom, kBorderTo, distance);
			return static_cast<uint8_t>(255 * (1 - dark) + 0.5f);
		}

		// How light the rim can get at that distance, 0 to 1.
		float RimLight(const Shape& shape, float strength, float distance)
		{
			const float line = kRimLine * Hill((distance - kRimLineAt) / (kRimLineWidth * shape.rimWidth));
			const float glow = kRimGlow * Hill((distance - kRimGlowAt) / (kRimGlowWidth * shape.rimWidth)) *
			                   SoftStep(kRimFrom, kRimGlowFullFrom, distance);
			return (line + glow) * (std::min)(kRimStrengthLimit, strength);
		}

		RimPoint MakeRimPoint(size_t index, float light, const Place& column, const Place& row)
		{
			const float length = hypotf(column.growth, row.growth) + kNotZero;
			return {static_cast<uint32_t>(index), static_cast<uint8_t>(light * 255 + 0.5f),
			        static_cast<int8_t>(column.growth / length * kFullFacing),
			        static_cast<int8_t>(row.growth / length * kFullFacing)};
		}
	}

	LensTables MakeLensTables(int width, int height, Kind kind, int strengthPercent)
	{
		const Shape& shape = ShapeOf(kind);
		const float strength = strengthPercent / 100.0f;
		const float inside = powf(kDistanceMattersFrom, shape.roundness);
		const size_t points = static_cast<size_t>(width) * height;
		LensTables tables;
		tables.sources.resize(points / 2);
		tables.glassLight.resize(points);
		tables.border.resize(points);
		tables.firstPair.assign(height, width / 2);
		tables.endPair.assign(height, 0);
		std::vector<Place> columns(width);
		for (int x = 0; x < width; ++x)
			columns[x] = PlaceOf(x, width, shape.middleX, shape.halfWidth, shape.roundness);
		for (int y = 0; y < height; ++y)
		{
			const Place row = PlaceOf(y, height, shape.middleY, shape.halfHeight, shape.roundness);
			for (int x = 0; x < width; ++x)
			{
				const Place& column = columns[x];
				const size_t index = static_cast<size_t>(y) * width + x;
				if (x % 2 == 0)  // from one point to the next the way hardly changes
					tables.sources[index / 2] = SourceOf(shape, strength, column.at, row.at, width, height);
				const float sum = column.distance + row.distance;
				const float distance = sum > inside ? powf(sum, 1 / shape.roundness) : 0;
				tables.glassLight[index] = GlassLight(strength, column.at, row.at, distance);
				tables.border[index] = BorderLight(strength, distance);
				if (distance >= kGlassEnd)
					continue;
				tables.firstPair[y] = (std::min)(tables.firstPair[y], x / 2);
				tables.endPair[y] = x / 2 + 1;
				const float light = distance > kRimFrom ? RimLight(shape, strength, distance) : 0;
				if (light > kRimInvisible)
					tables.rim.push_back(MakeRimPoint(index, light, column, row));
			}
		}
		return tables;
	}
}

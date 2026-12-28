// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See picture_faults.h. All of it follows from the pose alone, without random numbers of its own: the same pose always
// gives the same picture.
#include "picture_faults.h"

#include "screen_colours.h"

#include <algorithm>
#include <cmath>

namespace face
{
namespace
{
	constexpr int kRowMask = kPictureSize - 1;  // the picture's size is a power of 2

	// Where the middle of a robot's glass is in the picture: that shrinks towards it. The glass shows only about the
	// middle half of the picture's height.
	constexpr double kGlassMiddleX = 516;
	constexpr double kGlassMiddleY = 490;
	constexpr double kDarkGlass = 7;  // how bright the glass is without a picture, from 0 to 255

	// A number that looks random, but is always the same for the same two.
	uint32_t Scrambled(uint32_t a, uint32_t b)
	{
		uint32_t hash = a * 0x9E3779B1u ^ (b + 1) * 0x85EBCA77u;
		hash = (hash ^ hash >> 15) * 0xC2B2AE3Du;
		return hash ^ hash >> 13;
	}

	// One of 0 to count - 1.
	int Pick(uint32_t a, uint32_t b, int count)
	{
		return static_cast<int>(Scrambled(a, b) % count);
	}

	// ---- a torn picture

	constexpr uint32_t kTearBandSeed = 77;
	constexpr uint32_t kTearColourSeed = 5;

	struct TearStep
	{
		int freshPercent;  // so many of the bands have the new colour
		int aside;         // so far a band can slip
		int roll;          // so far the whole picture has rolled up or down
		float light;
	};
	constexpr TearStep kTearing[kTearSteps] = {
		{18, 26, 0, 1},
		{45, 90, 36, 0.9f},
		{74, 150, -170, 0.8f},
		{92, 70, -44, 0.95f},
		{100, 26, 9, 1.12f},
		{100, 7, 0, 1.05f},
	};

	int TearBandOf(int row)
	{
		int band = 0;
		for (int end = 0; end <= row; ++band)
			end += 22 + Pick(band, kTearBandSeed, 70);
		return band;
	}

	// While the picture turns red or grey again, bands of it slip aside, more and more of them have the new colour, and
	// it rolls once. Each band changes only once: nothing flashes.
	RowFault TornRow(const PictureState& picture, int row)
	{
		const TearStep& step = kTearing[picture.tearStep];
		const int band = TearBandOf(row);
		const int slip = Pick(band, picture.tearStep, 1000);
		const bool slipsFar = slip % 3 == 0;  // most bands slip only a little
		const bool isFresh = Pick(band, kTearColourSeed, 100) < step.freshPercent;
		return {(row + step.roll) & kRowMask,
		        static_cast<int>(step.aside * (slip - 500) / 500.0 * (slipsFar ? 1 : 0.25)), picture.red == isFresh,
		        step.light};
	}

	// ---- a slipping picture

	// Thin bands, and a third of them thick ones.
	int SlipBandOf(int row, uint32_t seed)
	{
		int band = 0;
		for (int end = 0; end <= row; ++band)
		{
			const bool isThin = Scrambled(band, seed) % 3 != 0;
			end += isThin ? 5 + Pick(band, seed + 1, 26) : 40 + Pick(band, seed + 1, 120);
		}
		return band;
	}

	// Bands that slip a little, a few of them far; now and then everything jumps up or down.
	RowFault SlippedRow(const PictureState& picture, int row)
	{
		const double much = picture.slip;
		const uint32_t seed = picture.slipSeed;
		const int band = SlipBandOf(row, seed);
		const int slip = Pick(band, seed + 2, 1000);
		const int rare = Pick(band, seed + 3, 100);
		const double reach = rare < 100 * much * much ? 190 * much : rare < 45 ? 9 : 0;
		const bool jumps = Pick(7, seed, 100) < 22 * much;
		const int jump = jumps ? static_cast<int>(much * (Pick(8, seed, 120) - 60)) : 0;
		const double light = 1 + much * 0.35 * (Pick(band, seed + 4, 100) - 50) / 50.0;
		return {(row + jump) & kRowMask, static_cast<int>(reach * (slip - 500) / 500.0), picture.red,
		        static_cast<float>(light)};
	}

	// ---- a screen that goes off

	struct ShrinkStep
	{
		double height;  // how high the picture still is: 1 is all of it
		double light;
	};
	constexpr ShrinkStep kShrinking[kFacelessStep] = {{0.74, 1.15}, {0.36, 1.4}, {0.09, 1.8}};

	// Then only a line is left, which becomes a dot.
	struct FadingLine
	{
		double width;      // of the line: 1 is as wide as the picture
		double thickness;  // in points
		double light;
	};
	constexpr FadingLine kLines[kOffSteps - kFacelessStep] = {
		{1, 5, 1.15},
		{0.3, 5.5, 1.25},
		{0.07, 6, 1.2},
		{0.009, 8, 1},
		{0.006, 6, 0.4},
		{0, 1, 0},
	};
	constexpr float kLineBrightness = 122;
	constexpr double kGlow = 0.16;       // around the line
	constexpr double kGlowHeight = 46;   // in points
	constexpr double kSoftEnds = 7;      // of the line, in points
	constexpr double kBluePart = 0.97;   // a little less than of the others: a slightly warm light
}

bool IsFlawless(const PictureState& picture)
{
	return picture.tearStep < 0 && picture.slip <= 0;
}

RowFault FaultOfRow(const PictureState& picture, int row)
{
	return picture.tearStep >= 0 ? TornRow(picture, row) : SlippedRow(picture, row);
}

// Each row becomes the mean of the rows that it takes the place of.
void ShrinkPicture(std::vector<uint8_t>& picture, int offStep, const FaceLook& look)
{
	const ShrinkStep& step = kShrinking[offStep];
	uint32_t* const points = reinterpret_cast<uint32_t*>(picture.data());
	const std::vector<uint32_t> whole(points, points + kPictureSize * kPictureSize);
	const uint32_t glass = Packed(ShownFor(kDarkGlass, look.colour), look.brightness);
	std::vector<uint32_t> sums(kPictureSize * 3);
	for (int y = 0; y < kPictureSize; ++y)
	{
		uint32_t* to = points + static_cast<size_t>(y) * kPictureSize;
		const int from = static_cast<int>(floor((y - kGlassMiddleY) / step.height + kGlassMiddleY));
		const int end = static_cast<int>(floor((y + 1 - kGlassMiddleY) / step.height + kGlassMiddleY));
		if (from < 0 || end > kPictureSize)
		{
			std::fill(to, to + kPictureSize, glass);
			continue;
		}
		const int rows = (std::max)(1, end - from);
		std::fill(sums.begin(), sums.end(), 0);
		for (int k = 0; k < rows; ++k)
		{
			const size_t row = (std::min)(from + k, kPictureSize - 1);
			const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&whole[row * kPictureSize]);
			for (int x = 0; x < kPictureSize; ++x)
				for (int colour = 0; colour < 3; ++colour)
					sums[x * 3 + colour] += bytes[x * 4 + colour];
		}
		const float light = static_cast<float>(step.light / rows);
		for (int x = 0; x < kPictureSize; ++x)
		{
			uint32_t point = 0xFF;
			for (int colour = 2; colour >= 0; --colour)
				point = point << 8 | static_cast<uint32_t>((std::min)(255.0f, sums[x * 3 + colour] * light + 0.5f));
			to[x] = point;
		}
	}
}

void DrawFacelessScreen(int offStep, int size, uint32_t* picture, const FaceLook& look)
{
	const FadingLine& line = kLines[offStep - kFacelessStep];
	const double scale = kPictureSize / static_cast<double>(size);
	const GreysInColour colours(look.colour, look.brightness);
	std::vector<float> across(size);
	for (int x = 0; x < size; ++x)
	{
		const double beyond = (std::max)(0.0, fabs((x + 0.5) * scale - kGlassMiddleX) - line.width * kPictureSize / 2);
		across[x] = static_cast<float>(exp(-beyond * beyond / (2 * kSoftEnds * kSoftEnds)));
	}
	for (int y = 0; y < size; ++y)
	{
		const double away = (y + 0.5) * scale - kGlassMiddleY;
		const double core = exp(-away * away / (2 * line.thickness * line.thickness));
		const double glow = kGlow * exp(-away * away / (2 * kGlowHeight * kGlowHeight));
		const float down = static_cast<float>(line.light * (core + glow));
		for (int x = 0; x < size; ++x)
		{
			const double light = kDarkGlass + kLineBrightness * down * across[x];
			uint32_t& point = picture[static_cast<size_t>(y) * size + x];
			if (!look.colour.isUsual)
			{
				point = colours.At(light);
				continue;
			}
			const uint32_t grey = static_cast<uint32_t>((std::min)(255.0, light * look.brightness + 0.5));
			const uint32_t blue = static_cast<uint32_t>(grey * kBluePart);
			point = 0xFF000000 | grey << 16 | grey << 8 | blue;
		}
	}
}
}

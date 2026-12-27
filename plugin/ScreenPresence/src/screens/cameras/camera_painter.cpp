// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See camera_painter.h. Places in a view are counted in 1/65536 of a point, light in 1/256 of the full one. All the
// numbers of the effects were chosen by eye.
#include "camera_painter.h"

#include "../../faces/drawing/smaller_copies.h"
#include "../../util/random.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace
{
	constexpr int kPointFraction = 65536;
	constexpr int kFullLight = 256;
	constexpr int kColours = 3;  // blue, green, red
	constexpr uint32_t kOpaque = 0xFF;

	constexpr int kGrainWidth = 256;
	constexpr int kGrainRows = 256;
	constexpr double kGrainSpread = 9;
	constexpr double kMostGrain = 30;
	constexpr int kGrainPerRow = 251;  // so far on in the grain the next row begins; a prime number, so nothing repeats

	// The flicker, as shares of the light: a ripple, some chance, and now and then the light drops for one picture.
	constexpr double kRipple = 0.025;
	constexpr double kRippleSpeed = 47;
	constexpr double kChanceFlicker = 0.03;
	constexpr double kLightDrop = 0.25;
	constexpr uint32_t kDropOneIn = 40;

	// A lighter band that moves down over the picture, and on for a quarter of its height below it.
	constexpr double kBandSeconds = 6.5;
	constexpr double kBandWay = 1.25;
	constexpr double kBandHeight = 0.09;
	constexpr double kBandLight = 0.12;

	// Two rows a little lighter, two a little darker, and so on.
	constexpr double kLightRow = 1.03;
	constexpr double kDarkRow = 0.95;

	// While the picture settles: how far it rolls and how far its strips are pushed aside, as shares of its size.
	constexpr double kFarthestRoll = 0.45;
	constexpr double kFarthestTear = 0.09;
	constexpr int kStrips = 14;
	constexpr double kStripChangesPerSecond = 12;

	constexpr uint32_t kFirstSnowTone = 40;
	constexpr uint32_t kSnowTones = 170;

	// How light a screen is so far from its edge, which is a share of its size: darker towards it.
	double LightNearEdge(double distance)
	{
		if (distance < 0.03)
			return 0.3 + distance * 9;
		if (distance < 0.1)
			return 0.57 + (distance - 0.03) * 4.6;
		if (distance < 0.2)
			return 0.892 + (distance - 0.1) * 1.08;
		return 1;
	}

	double DistanceFromEdge(int point, int size)
	{
		return (std::min)(point + 0.5, size - point - 0.5) / size;
	}

	template <size_t Size>
	void FillLightAcross(std::array<int, Size>& light)
	{
		const int size = static_cast<int>(Size);
		for (int x = 0; x < size; ++x)
			light[x] = static_cast<int>(kFullLight * LightNearEdge(DistanceFromEdge(x, size)));
	}

	// How far a strip of the picture is pushed aside, -1 to 1: another way each time, but the same for all of its rows.
	// The two factors are prime numbers, which is random enough.
	double AsideOf(int strip, double seconds)
	{
		const int number = strip * 7919 + static_cast<int>(seconds * kStripChangesPerSecond) * 31;
		return (number % 100 - 50) / 50.0;
	}

	size_t PointsWithCopies(int size)
	{
		size_t points = 0;
		for (int level = 0; level < kCameraTextureLevels; ++level)
			points += static_cast<size_t>(size >> level) * (size >> level);
		return points;
	}

	PaintedScreen NewPicture(int part)
	{
		const size_t points = PointsWithCopies(kScreenPlaces[part].size);
		PaintedScreen picture;
		picture.part = part;
		picture.points.resize(points);
		picture.glow.resize(points);
		return picture;
	}

	void AddSmallerCopies(std::vector<uint32_t>& points, int size)
	{
		uint32_t* from = points.data();
		for (int level = 1; level < kCameraTextureLevels; ++level, size /= 2)
		{
			uint32_t* const half = from + static_cast<size_t>(size) * size;
			face::HalvePicture(reinterpret_cast<const uint8_t*>(from), size, size, reinterpret_cast<uint8_t*>(half));
			from = half;
		}
	}

	// Writes one point, lit as it is at its place on the screen, and its glow.
	inline void WritePoint(const int (&colour)[kColours], int light, const uint8_t* glowOfTones, uint32_t& point,
	                       uint32_t& glow)
	{
		uint32_t shown = kOpaque;
		uint32_t glowing = kOpaque;
		for (int i = kColours - 1; i >= 0; --i)
		{
			const int tone = std::clamp(colour[i] * light >> 8, 0, 255);
			shown = shown << 8 | tone;
			glowing = glowing << 8 | glowOfTones[tone * kColours + i];
		}
		point = shown;
		glow = glowing;
	}
}

// What all rows of a picture have in common.
struct CameraPainter::Plan
{
	CameraShot shot;
	CameraView view;
	int size = 0;             // of the screen
	int left = 0;             // where the picture begins in the view
	int top = 0;
	int step = 0;             // from one point of the picture to the next
	int rolled = 0;           // so many rows
	int farthestTear = 0;     // in points
	int grainStrength = 0;    // 256 = as usual
	uint32_t grainStart = 0;  // which piece of the grain
	double flicker = 1;       // how much of the light there is
	double bandRow = 0;       // where the lighter band is

	int LightOf(int y) const;
};

struct CameraPainter::Row
{
	int y;
	int light;
	uint32_t* points;
	uint32_t* glow;
};

CameraPainter::CameraPainter(const CameraFile& file) : file_(file), grain_(kGrainWidth * kGrainRows)
{
	std::mt19937& random = RandomSource();
	for (int8_t& grain : grain_)
	{
		const double value = std::normal_distribution<double>(0, kGrainSpread)(random);
		grain = static_cast<int8_t>(std::clamp(value, -kMostGrain, kMostGrain));
	}
	FillLightAcross(lightAcrossSmall_);
	FillLightAcross(lightAcrossLarge_);
}

PaintedScreen CameraPainter::Draw(int screen, const CameraShot& shot) const
{
	PaintedScreen picture = NewPicture(screen);
	const int size = kScreenPlaces[screen].size;
	std::mt19937& random = RandomSource();
	const Plan plan = PlanOf(shot, size, random);
	uint32_t snowTone = kFirstSnowTone;
	for (int y = 0; y < size; ++y)
	{
		const size_t start = static_cast<size_t>(y) * size;
		const Row row = {y, plan.LightOf(y), &picture.points[start], &picture.glow[start]};
		if (shot.isSnow)
			DrawSnowRow(plan, row, snowTone, random);
		else
			DrawViewRow(plan, row);
	}
	AddSmallerCopies(picture.points, size);
	AddSmallerCopies(picture.glow, size);
	return picture;
}

CameraPainter::Plan CameraPainter::PlanOf(const CameraShot& shot, int size, std::mt19937& random) const
{
	Plan plan;
	plan.shot = shot;
	plan.view = file_.View(shot.view);
	plan.size = size;
	plan.left = static_cast<int>(shot.left * plan.view.size * kPointFraction);
	plan.top = static_cast<int>(shot.top * plan.view.size * kPointFraction);
	plan.step = static_cast<int>(kPartOfViewSeen * plan.view.size / size * kPointFraction);
	if (shot.unsettled > 0 && shot.noise > 0)
	{
		plan.rolled = static_cast<int>(shot.unsettled * shot.unsettled * kFarthestRoll * size);
		plan.farthestTear = static_cast<int>(shot.unsettled * kFarthestTear * size);
	}
	const double ripple = kRipple * sin(shot.seconds * kRippleSpeed + shot.seed);
	const double drop = random() % kDropOneIn == 0 ? kLightDrop : 0;
	const double chance = kChanceFlicker * (static_cast<int>(random() % 100) / 50.0 - 1);
	plan.flicker = 1 + shot.noise * (ripple + chance - drop);
	plan.grainStrength = static_cast<int>(256 * shot.noise);
	plan.bandRow = fmod(shot.seconds / kBandSeconds + shot.seed, kBandWay) * size;
	plan.grainStart = random();
	return plan;
}

int CameraPainter::Plan::LightOf(int y) const
{
	const double fromBand = (y - bandRow) / (kBandHeight * size);
	const double band = 1 + kBandLight * shot.noise * exp(-fromBand * fromBand);
	const double line = y & 2 ? kDarkRow : kLightRow;
	return static_cast<int>(kFullLight * flicker * LightNearEdge(DistanceFromEdge(y, size)) * band * line);
}

const int* CameraPainter::LightAcross(int size) const
{
	return size == kSmallScreenSize ? lightAcrossSmall_.data() : lightAcrossLarge_.data();
}

// Each point is mixed from the four points of the view around its place there.
void CameraPainter::DrawViewRow(const Plan& plan, const Row& row) const
{
	const CameraView& view = plan.view;
	const int rowInPicture = (row.y + plan.rolled) % plan.size;
	const int strip = rowInPicture / (plan.size / kStrips);
	const int aside = plan.farthestTear
		? static_cast<int>(AsideOf(strip, plan.shot.seconds) * plan.farthestTear)
		: 0;
	const int down = plan.top + rowInPicture * plan.step;
	const int viewRow = std::clamp(down >> 16, 0, view.size - 2);
	const int lowerShare = down >> 8 & 255;
	const uint8_t* const upperRow = view.pixels + static_cast<size_t>(viewRow) * view.size * kColours;
	const uint8_t* const lowerRow = upperRow + static_cast<size_t>(view.size) * kColours;
	const int8_t* const grain = &grain_[(plan.grainStart + row.y * kGrainPerRow) & ((kGrainRows - 1) * kGrainWidth)];
	const int* const lightAcross = LightAcross(plan.size);
	const uint8_t* const glowOfTones = file_.GlowOfTones();

	int across = plan.left + aside * plan.step;
	for (int x = 0; x < plan.size; ++x, across += plan.step)
	{
		const int column = std::clamp(across >> 16, 0, view.size - 2) * kColours;
		const int rightShare = across >> 8 & 255;
		const uint8_t* const upper = upperRow + column;
		const uint8_t* const lower = lowerRow + column;
		const int dirt = grain[(x + plan.grainStart) & (kGrainWidth - 1)] * plan.grainStrength >> 8;
		int colour[kColours];
		for (int i = 0; i < kColours; ++i)
		{
			const int above = upper[i] * (256 - rightShare) + upper[i + kColours] * rightShare;
			const int below = lower[i] * (256 - rightShare) + lower[i + kColours] * rightShare;
			colour[i] = ((above * (256 - lowerShare) + below * lowerShare) >> 16) + dirt;
		}
		WritePoint(colour, row.light * lightAcross[x] >> 8, glowOfTones, row.points[x], row.glow[x]);
	}
}

// Snow is a little green. One point in three is like the one before it. tone: of the last point.
void CameraPainter::DrawSnowRow(const Plan& plan, const Row& row, uint32_t& tone, std::mt19937& random) const
{
	const int* const lightAcross = LightAcross(plan.size);
	const uint8_t* const glowOfTones = file_.GlowOfTones();
	for (int x = 0; x < plan.size; ++x)
	{
		if (random() % 3)
			tone = random() % kSnowTones;
		const int paler = static_cast<int>(tone * 3 / 4);
		const int colour[kColours] = {paler, static_cast<int>(tone), paler};
		WritePoint(colour, row.light * lightAcross[x] >> 8, glowOfTones, row.points[x], row.glow[x]);
	}
}

PaintedScreen CameraPainter::DrawDarkGlass() const
{
	PaintedScreen picture = NewPicture(kDarkScreen);
	const auto fill = [](std::vector<uint32_t>& points, const uint8_t* colour) {
		for (int i = 0; i < CameraFile::kDarkGlassSize * CameraFile::kDarkGlassSize; ++i, colour += kColours)
			points[i] = kOpaque << 24 | colour[2] << 16 | colour[1] << 8 | colour[0];
	};
	fill(picture.points, file_.DarkGlass());
	fill(picture.glow, file_.DarkGlassGlow());
	AddSmallerCopies(picture.points, CameraFile::kDarkGlassSize);
	AddSmallerCopies(picture.glow, CameraFile::kDarkGlassSize);
	return picture;
}

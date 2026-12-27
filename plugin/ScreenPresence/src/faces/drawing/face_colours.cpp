// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See face_colours.h. While a robot fights, the game shows another picture on its screen (*_alert.dds), and the tables
// below were made by comparing those with the usual pictures (*_neutral.dds): they say how red, green and blue the game
// shows each grey then. The screen can't show a brightness over 121 any lighter; what is above that in the tables is
// for the few parts of our drawings that are lighter than anything in the game's.
#include "face_colours.h"

#include "../face_file.h"
#include "../geometry.h"

#include <algorithm>

namespace face
{
namespace
{
	constexpr CurvePoint kUsualRed[] = {
		{0, 10}, {44, 60}, {56, 74}, {70, 93}, {85, 110}, {103, 122}, {121, 126}, {255, 255}};

	// His smoke and his cigarette are lighter than the wall and stay red.
	constexpr CurvePoint kVictorGreen[] = {
		{0, 0}, {44, 8}, {56, 12}, {70, 21}, {85, 32}, {103, 44}, {121, 50}, {142, 55}, {255, 90}};
	constexpr CurvePoint kVictorBlue[] = {
		{0, 0}, {44, 5}, {56, 8}, {70, 16}, {85, 27}, {103, 35}, {121, 39}, {142, 42}, {255, 70}};

	// Her skin and her flower are lighter than the wall and go to a pale pink, or they would sink into the red.
	constexpr CurvePoint kJaneGreen[] = {
		{0, 0}, {44, 8}, {56, 12}, {70, 21}, {85, 32}, {92, 39}, {103, 70}, {112, 94}, {121, 108}, {255, 240}};
	constexpr CurvePoint kJaneBlue[] = {
		{0, 0}, {44, 5}, {56, 8}, {70, 16}, {85, 27}, {92, 33}, {103, 59}, {112, 82}, {121, 96}, {255, 230}};

	// In police_alert.dds his skin is bright red, on a darker wall.
	constexpr CurvePoint kPoliceRed[] = {
		{0, 8}, {44, 46}, {60, 62}, {85, 86}, {100, 113}, {110, 124}, {121, 127}, {255, 255}};
	constexpr CurvePoint kPoliceGreen[] = {{0, 0}, {60, 6}, {85, 11}, {100, 27}, {110, 38}, {121, 62}, {255, 120}};
	constexpr CurvePoint kPoliceBlue[] = {{0, 0}, {60, 4}, {85, 8}, {100, 21}, {110, 30}, {121, 50}, {255, 100}};

	// infantry_alert.dds is purely red. The lightest parts stay a little lighter, or his eyes would be lost in his
	// face.
	constexpr CurvePoint kArmyRed[] = {
		{0, 0}, {44, 49}, {60, 63}, {76, 82}, {92, 98}, {104, 114}, {112, 122}, {121, 127}, {255, 255}};
	constexpr CurvePoint kArmyGreen[] = {{0, 0}, {100, 0}, {110, 9}, {119, 40}, {125, 44}, {255, 90}};
	constexpr CurvePoint kArmyBlue[] = {{0, 0}, {100, 0}, {110, 7}, {119, 32}, {125, 35}, {255, 70}};

	struct AlertCurves
	{
		Curve red;
		Curve green;
		Curve blue;
	};

	AlertCurves AlertCurvesOf(FaceKind kind)
	{
		switch (kind)
		{
		case FaceKind::kJane:
			return {kUsualRed, kJaneGreen, kJaneBlue};
		case FaceKind::kPolice:
			return {kPoliceRed, kPoliceGreen, kPoliceBlue};
		case FaceKind::kArmy:
			return {kArmyRed, kArmyGreen, kArmyBlue};
		default:
			return {kUsualRed, kVictorGreen, kVictorBlue};
		}
	}

	struct Colour
	{
		double red;
		double green;
		double blue;
	};

	Colour ColourAt(const float* table, int tone)
	{
		return {table[tone * 3], table[tone * 3 + 1], table[tone * 3 + 2]};
	}

	double Grey(const Colour& colour)
	{
		return 0.299 * colour.red + 0.587 * colour.green + 0.114 * colour.blue;
	}

	uint32_t Packed(const Colour& colour, double brightness)
	{
		uint32_t packed = 0xFF;
		for (const double part : {colour.red, colour.green, colour.blue})
			packed = packed << 8 | static_cast<uint32_t>(std::clamp(part * brightness + 0.5, 0.0, 255.0));
		return packed;
	}
}

void MakeColours(const FaceFile& face, double brightness, FaceColours& colours)
{
	const AlertCurves alert = AlertCurvesOf(face.kind);
	for (int tone = 0; tone < kToneCount; ++tone)
	{
		const Colour calm = ColourAt(face.colours, tone);
		colours.calm[tone] = Packed(calm, brightness);
		if (face.alertColours)
		{
			colours.red[tone] = Packed(ColourAt(face.alertColours, tone), brightness);
			continue;
		}
		const double grey = Grey(calm);
		const Colour red = {alert.red.ValueAt(grey), alert.green.ValueAt(grey), alert.blue.ValueAt(grey)};
		colours.red[tone] = Packed(red, brightness);
	}
}
}

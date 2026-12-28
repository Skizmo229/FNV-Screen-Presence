// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See screen_colours.h. The wall behind a face, a grey of about 92, gets the colour itself; what is darker goes to
// black with it.
//
// A screen can't show more than about 121 of any colour (see face_colours.cpp). So the lightest greys don't get lighter
// than that but paler, as on a real screen of one colour: that keeps smoke, teeth and eyes apart from the wall.
#include "screen_colours.h"

#include "../geometry.h"

#include <algorithm>

namespace face
{
namespace
{
	// How much a pure colour has of its strongest part for each grey. That is more than the grey has: with only one or
	// two of the three parts, the screen would look darker.
	constexpr CurvePoint kStrongestPart[] = {{0, 0}, {44, 58}, {70, 91}, {92, 114}, {121, 127}, {255, 255}};

	// How pale it gets: 0 is the colour itself, 1 white.
	constexpr CurvePoint kPaleness[] = {{0, 0}, {85, 0}, {121, 0.42}, {255, 0.72}};

	// However dark the colour is that somebody chooses, the face can still be seen.
	constexpr double kDarkest = 0.25;
}

double GreyOf(const Colour& colour)
{
	return 0.299 * colour.red + 0.587 * colour.green + 0.114 * colour.blue;
}

Colour ShownFor(double grey, const ScreenColour& screen)
{
	if (screen.isUsual)
		return {grey, grey, grey};
	const double most = (std::max)({screen.red, screen.green, screen.blue});
	const double least = (std::min)({screen.red, screen.green, screen.blue});
	const double purity = most > 0 ? 1 - least / most : 0;
	const double light = (std::max)(most / 255, kDarkest);
	const double strongest = grey + (Curve(kStrongestPart).ValueAt(grey) - grey) * purity;
	const double paleness = Curve(kPaleness).ValueAt(grey);
	const auto part = [&](uint8_t own) {
		const double share = most > 0 ? own / most : 1;
		return light * strongest * (share + (1 - share) * paleness);
	};
	return {part(screen.red), part(screen.green), part(screen.blue)};
}

uint32_t Packed(const Colour& colour, double brightness)
{
	uint32_t packed = 0xFF;
	for (const double part : {colour.red, colour.green, colour.blue})
		packed = packed << 8 | static_cast<uint32_t>(std::clamp(part * brightness + 0.5, 0.0, 255.0));
	return packed;
}

GreysInColour::GreysInColour(const ScreenColour& screen, double brightness) : colours_(kToneCount)
{
	for (int tone = 0; tone < kToneCount; ++tone)
		colours_[tone] = Packed(ShownFor(static_cast<double>(tone) / kTonesPerBrightness, screen), brightness);
}
}

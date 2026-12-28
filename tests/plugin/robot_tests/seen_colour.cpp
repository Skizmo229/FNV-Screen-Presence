// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See seen_colour.h.
#include "seen_colour.h"

#include <algorithm>

bool IsInColour(const Picture& seen, SeenColour colour)
{
	const double red = MeanBrightness(seen, kRed);
	const double green = MeanBrightness(seen, kGreen);
	const double blue = MeanBrightness(seen, kBlue);
	switch (colour)
	{
	case SeenColour::kAmber:
		return red > 1.2 * green && green > 1.5 * blue && red < 2 * green;  // more would be the red of a fight
	case SeenColour::kGreen:
		return green > 1.3 * red && green > 1.2 * blue;
	case SeenColour::kBlue:
		return blue > 1.2 * green && green > 1.2 * red;
	case SeenColour::kViolet:
		return blue > 1.1 * red && red > 1.2 * green;
	default:
		return (std::max)({red, green, blue}) < 1.25 * (std::min)({red, green, blue});
	}
}

void Choose(ColourChoice& setting, SeenColour colour)
{
	constexpr ColourChoice::Which kWhich[] = {ColourChoice::kNone, ColourChoice::kAmber, ColourChoice::kGreen,
	                                          ColourChoice::kBlue, ColourChoice::kCustom};
	setting = {};
	setting.which = kWhich[static_cast<int>(colour)];
}

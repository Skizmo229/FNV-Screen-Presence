// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What a screen of one colour (face_look.h) shows in place of each grey.
#pragma once

#include "../face_limits.h"
#include "../face_look.h"

#include <cstdint>
#include <vector>

namespace face
{
// Red, green and blue, from 0 to 255.
struct Colour
{
	double red;
	double green;
	double blue;
};

// How light a colour is, as a grey.
double GreyOf(const Colour& colour);

// The colour for a grey as it is in the textures of the robots' screens. With the usual colour: the grey itself.
Colour ShownFor(double grey, const ScreenColour& screen);

// As it is in a picture: 0xFFRRGGBB.
uint32_t Packed(const Colour& colour, double brightness = 1);

// The same for all greys at once, for whoever paints a whole picture.
class GreysInColour
{
public:
	explicit GreysInColour(const ScreenColour& screen, double brightness = 1);

	// grey: from 0 to 255.
	uint32_t At(double grey) const { return colours_[static_cast<int>(grey * kTonesPerBrightness)]; }

private:
	std::vector<uint32_t> colours_;
};
}

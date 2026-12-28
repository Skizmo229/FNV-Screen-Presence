// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// How a face is shown, whatever it does: what the settings say about its brightness and its colour.
#pragma once

#include <cstdint>

namespace face
{
// The colour of a screen, as if its picture tube could only show that one.
struct ScreenColour
{
	bool isUsual = true;  // as in the game: grey on the robots, green on the big screen; then the rest means nothing
	uint8_t red = 0;
	uint8_t green = 0;
	uint8_t blue = 0;

	bool operator==(const ScreenColour& other) const
	{
		return isUsual ? other.isUsual :
		                 !other.isUsual && red == other.red && green == other.green && blue == other.blue;
	}
	bool operator!=(const ScreenColour& other) const { return !(*this == other); }
};

// Those that have a name in the settings menu.
constexpr ScreenColour kUsualScreen = {};
constexpr ScreenColour kAmberScreen = {false, 255, 173, 63};
constexpr ScreenColour kGreenScreen = {false, 121, 255, 160};
constexpr ScreenColour kBlueScreen = {false, 106, 169, 255};

struct FaceLook
{
	double brightness = 1;  // 1 is as light as the game's own picture
	ScreenColour colour;
};
}

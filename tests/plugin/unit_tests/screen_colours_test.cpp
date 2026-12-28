// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// faces/drawing/screen_colours.h: a drawing in greys stays the same drawing in another colour.
#include "unit_tests.h"

#include "faces/drawing/screen_colours.h"
#include "shared/checks.h"

#include <algorithm>
#include <cmath>

namespace
{
	using face::Colour;
	using face::ScreenColour;

	constexpr ScreenColour kOtherColours[] = {face::kAmberScreen, face::kGreenScreen, face::kBlueScreen,
	                                          {false, 190, 120, 255}, {false, 255, 0, 0}, {false, 40, 90, 60}};
	constexpr int kGreys = 256;

	// How far a colour is from grey: 0 is grey, 1 the purest colour.
	double PurityOf(const Colour& colour)
	{
		const double most = (std::max)({colour.red, colour.green, colour.blue});
		return 1 - (std::min)({colour.red, colour.green, colour.blue}) / most;
	}

	void LighterStaysLighter()
	{
		bool isRising = true;
		for (ScreenColour screen : kOtherColours)
		{
			for (int grey = 1; grey < kGreys; ++grey)
			{
				const Colour darker = face::ShownFor(grey - 1, screen);
				const Colour lighter = face::ShownFor(grey, screen);
				// a pure colour doesn't have all three parts
				isRising = isRising && lighter.red >= darker.red && lighter.green >= darker.green &&
				           lighter.blue >= darker.blue && face::GreyOf(lighter) > face::GreyOf(darker);
			}
		}
		Check(isRising, "the colours of the screens: what is lighter in grey is lighter in each of them");
	}

	void EndsOfTheScale()
	{
		constexpr double kSkin = 60;
		constexpr double kSmoke = 200;
		bool isBlack = true;
		bool isPaler = true;
		for (ScreenColour screen : kOtherColours)
		{
			isBlack = isBlack && face::Packed(face::ShownFor(0, screen)) == 0xFF000000;
			isPaler = isPaler && PurityOf(face::ShownFor(kSmoke, screen)) < 0.7 * PurityOf(face::ShownFor(kSkin, screen));
		}
		Check(isBlack, "the colours of the screens: black stays black");
		Check(isPaler, "the colours of the screens: the lightest parts are paler");
	}

	void ColourItself()
	{
		constexpr double kWall = 85;
		const Colour wall = face::ShownFor(kWall, {false, 200, 100, 50});
		Check(fabs(wall.green / wall.red - 0.5) < 0.01 && fabs(wall.blue / wall.red - 0.25) < 0.01,
		      "the wall behind a face has the colour that was chosen");
		const Colour grey = face::ShownFor(kWall, {false, 255, 255, 255});
		Check(fabs(grey.red - kWall) < 0.01 && fabs(grey.blue - kWall) < 0.01, "white is the usual grey");
		Check(face::ShownFor(kWall, {false, 0, 0, 0}).green > 10, "with black the face can still be seen");
	}

	void UsualColour()
	{
		bool isSame = true;
		for (int grey = 0; grey < kGreys; ++grey)
			isSame = isSame && face::Packed(face::ShownFor(grey, face::kUsualScreen)) == (0xFF000000 | grey * 0x10101u);
		Check(isSame, "the usual colour of a screen changes nothing");
	}
}

void TestScreenColoursOfGreys()
{
	LighterStaysLighter();
	EndsOfTheScale();
	ColourItself();
	UsualColour();
}

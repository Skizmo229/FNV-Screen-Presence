// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The scan lines (glass/lens_tables.cpp), on pictures that are equally bright everywhere: there only the glass and the
// lines can be seen. See glass_tests.h.
#include "glass_tests.h"

#include "glass/glass_shape.h"
#include "glass/lens.h"
#include "shared/checks.h"
#include "shared/picture.h"

#include <algorithm>
#include <cmath>

namespace
{
	using crt_glass::kBigScreen;
	using crt_glass::kRobotScreen;

	constexpr uint8_t kBrightness = 160;

	struct Size
	{
		int width;
		int height;
	};
	constexpr Size kVideo = {1728, 1080};
	constexpr Size kRobot = {1024, 1024};
	constexpr Size kSmall = {256, 256};  // the snow, and a screen that is off

	Picture SeenEvenly(const Size& size, crt_glass::Kind kind, const crt_glass::Look& look)
	{
		Picture even(size.width, size.height);
		std::fill(even.points.begin(), even.points.end(), kBrightness);
		Picture seen(size.width, size.height);
		crt_glass::Lens(size.width, size.height, kind, look).Draw(even.points.data(), seen.points.data());
		return seen;
	}

	// What is seen down the middle of the picture, away from the edges.
	struct Column
	{
		int lines = 0;      // so many times it gets light
		int darkest = 255;
		int lightest = 0;

		explicit Column(const Picture& picture)
		{
			const int x = picture.width / 2;
			const int first = picture.height / 4;
			const int end = picture.height * 3 / 4;
			for (int y = first; y < end; ++y)
			{
				const int light = picture.At(x, y)[kGreen];
				darkest = std::min(darkest, light);
				lightest = std::max(lightest, light);
				lines += light > picture.At(x, y - 1)[kGreen] && light >= picture.At(x, y + 1)[kGreen];
			}
		}
	};

	void HowTheyLook(const char* name, const Size& size, crt_glass::Kind kind)
	{
		const Picture plain = SeenEvenly(size, kind, {kUsualStrength, 0});
		const Picture lined = SeenEvenly(size, kind, {kUsualStrength, 100});
		const Column column(lined);
		const double expected = crt_glass::ShapeOf(kind).scanLines / 2;  // in the half that is looked at
		const double lightLeft = MeanBrightness(lined, kGreen) / MeanBrightness(plain, kGreen);
		Tell("%s: %d lines in half of the picture; from %d to %d, where it is %d without them; %.0f %% of the light is "
		     "left",
		     name, column.lines, column.darkest, column.lightest,
		     plain.At(size.width / 2, size.height / 2)[kGreen], lightLeft * 100);
		Check(std::fabs(column.lines - expected) <= 2, "there are as many scan lines as there should be");
		Check(column.darkest < 0.62 * column.lightest && column.darkest > 0.4 * column.lightest,
		      "at 100 % it's about half as light between them");
		Check(lightLeft > 0.85 && lightLeft < 1, "the picture as a whole gets only a little darker");
	}

	void WithoutTheCurve()
	{
		constexpr int kCorner = 2;
		const Picture flat = SeenEvenly(kVideo, kBigScreen, {0, 100});
		const Column column(flat);
		const int corner = std::max(flat.At(kCorner, kCorner)[kGreen], flat.At(kCorner, kCorner + 3)[kGreen]);
		Check(column.darkest < 0.62 * column.lightest && corner > 0.9 * column.lightest,
		      "without the curved glass: the lines are there, and the picture goes right up to the frame");
	}

	void OnASmallPicture()
	{
		constexpr int kNothing = 2;
		const Column column(SeenEvenly(kSmall, kRobotScreen, {0, 100}));
		Tell("on a small picture it goes from %d to %d", column.darkest, column.lightest);
		Check(column.lightest - column.darkest <= kNothing,
		      "a picture that is too small for the lines gets no pattern that isn't there");
	}
}

void TestScanLines()
{
	HowTheyLook("the big screen", kVideo, kBigScreen);
	HowTheyLook("a robot", kRobot, kRobotScreen);
	WithoutTheCurve();
	OnASmallPicture();
}

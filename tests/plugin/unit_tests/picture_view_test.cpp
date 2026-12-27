// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// glass/picture_view.h: how a picture rolls, and when the player has moved enough for a new one.
#include "unit_tests.h"

#include "glass/picture_view.h"
#include "shared/checks.h"

#include <cstdint>
#include <vector>

namespace
{
	// A picture in which every point is another one: 256 x across + down.
	std::vector<uint32_t> NumberedPicture(int width, int height)
	{
		std::vector<uint32_t> picture;
		for (int y = 0; y < height; ++y)
			for (int x = 0; x < width; ++x)
				picture.push_back(x * 256 + y);
		return picture;
	}

	// Whether each point of the rolled picture shows the one that expected(x, y) says.
	template <class Expected>
	bool RollsTo(const crt_glass::Roll& roll, Expected expected)
	{
		constexpr int kWidth = 16;
		constexpr int kHeight = 8;
		const std::vector<uint32_t> picture = NumberedPicture(kWidth, kHeight);
		std::vector<uint32_t> rolled(picture.size());
		crt_glass::RollPicture(reinterpret_cast<const uint8_t*>(picture.data()),
		                       reinterpret_cast<uint8_t*>(rolled.data()), kWidth, kHeight, roll);
		for (int y = 0; y < kHeight; ++y)
			for (int x = 0; x < kWidth; ++x)
				if (rolled[y * kWidth + x] != static_cast<uint32_t>(expected(x, y)))
					return false;
		return true;
	}

	void PicturesThatRoll()
	{
		crt_glass::Roll still;
		crt_glass::Roll wholeTimes;
		wholeTimes.runAcross = -2;
		wholeTimes.runDown = 3;
		const auto unchanged = [](int x, int y) { return x * 256 + y; };
		Check(!still.ChangesPicture() && !wholeTimes.ChangesPicture() && RollsTo(still, unchanged) &&
		          RollsTo(wholeTimes, unchanged),
		      "a picture that has run through a whole number of times is where it began");
		crt_glass::Roll down;
		down.runDown = 0.25f;
		Check(down.ChangesPicture() && RollsTo(down, [](int x, int y) { return x * 256 + (y + 2) % 8; }),
		      "a picture that rolls down begins anew at its edge");
		crt_glass::Roll across;
		across.runAcross = 0.5f;
		Check(across.ChangesPicture() && RollsTo(across, [](int x, int y) { return (x + 8) % 16 * 256 + y; }),
		      "the same to the side");
		crt_glass::Roll twice;
		twice.visibleWidth = 2;
		twice.runAcross = 0.5f;
		Check(RollsTo(twice, [](int x, int y) { return (2 * x + 1) % 16 * 256 + y; }),
		      "twice the width: it is seen two times side by side");
	}

	void PlacesOfThePlayer()
	{
		crt_glass::View front;
		crt_glass::View nearly;
		nearly.fromRight = 0.01f;
		crt_glass::View aside;
		aside.fromRight = 0.02f;
		crt_glass::View above;
		above.fromAbove = 0.02f;
		Check(front.IsNear(nearly) && !front.IsNear(aside) && !front.IsNear(above),
		      "a step of half a degree is worth no new picture, one of a degree is");
	}
}

void TestPictureView()
{
	PicturesThatRoll();
	PlacesOfThePlayer();
}

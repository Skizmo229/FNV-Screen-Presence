// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Whether the movement of Mr. House's head is told apart from that of his face. See unit_tests.h.
#include "unit_tests.h"

#include "shared/checks.h"
#include "video/face_movement.h"

#include <algorithm>
#include <cmath>

namespace
{
	constexpr int kWidth = 864;
	constexpr int kHeight = 540;

	// Places in the picture, as parts of its width and height.
	constexpr double kMiddle = 0.486;
	constexpr double kEyes = 0.46;
	constexpr double kNose = 0.55;
	constexpr double kEar = 0.33;

	// A round head on a dark ground, with something like hair and skin on it, and brows. nod: so many pixels his nose has
	// gone down; the outline stays where it is. frown: so many pixels his brows have.
	PixelBuffer DrawHead(double nod, double frown)
	{
		PixelBuffer picture(static_cast<size_t>(kWidth) * kHeight * kBytesPerPixel, 0);
		for (int y = 0; y < kHeight; ++y)
			for (int x = 0; x < kWidth; ++x)
			{
				const double across = ((x + .5) / kWidth - kMiddle) / 0.15;
				const double along = ((y + .5) / kHeight - 0.42) / 0.42;
				const double fromMiddle = across * across + along * along;
				if (fromMiddle >= 1)
					continue;
				const double skinY = y - nod * sqrt(1 - fromMiddle);
				double grey = 130 + 40 * sin(x / 9.0) * cos(skinY / 11.0) + 30 * sin((x + 2 * skinY) / 23.0);
				if (fabs(skinY - frown - 0.41 * kHeight) < 7 && fabs(across) > 0.15 && fabs(across) < 0.65)
					grey = 20;
				std::fill_n(&picture[(static_cast<size_t>(y) * kWidth + x) * kBytesPerPixel], kBytesPerPixel,
				            static_cast<uint8_t>(grey));
			}
		return picture;
	}

	double DownAt(const FaceMovement& movement, double x, double y)
	{
		return movement.down.Between(static_cast<float>(x * kWidth / FaceMovement::kCell - .5),
		                             static_cast<float>(y * kHeight / FaceMovement::kCell - .5));
	}
}

void TestHeadMovement()
{
	constexpr double kNod = 8;
	constexpr double kFrown = 10;
	const PixelBuffer before = DrawHead(0, 0);

	const FaceMovement nod = FindHeadMovement(before, DrawHead(kNod, 0), kWidth, kHeight);
	Tell("(he nods by %.0f: his nose goes down by %.1f, his ear by %.1f)", kNod, DownAt(nod, kMiddle, kNose),
	     DownAt(nod, kEar, kEyes));
	Check(std::abs(DownAt(nod, kMiddle, kNose) - kNod) < 1.5 && std::abs(DownAt(nod, kEar, kEyes)) < 1.5,
	      "when he nods, his face goes down, but not his ears");

	const FaceMovement frown = FindHeadMovement(before, DrawHead(0, kFrown), kWidth, kHeight);
	Tell("(he frowns by %.0f: his head goes down by %.1f)", kFrown, DownAt(frown, kMiddle, kEyes));
	Check(std::abs(DownAt(frown, kMiddle, kEyes)) < 0.5 && frown.farthestPixels < 1,
	      "when he frowns, his head doesn't move, nor do his eyes");

	const FaceMovement both = FindHeadMovement(before, DrawHead(-kNod, kFrown), kWidth, kHeight);
	Check(std::abs(DownAt(both, kMiddle, kEyes) + kNod) < 1.5, "he frowns while his head goes up: his eyes go up with it");
}

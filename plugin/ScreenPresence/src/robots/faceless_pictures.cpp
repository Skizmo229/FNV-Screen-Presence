// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See faceless_pictures.h.
#include "faceless_pictures.h"

#include "../faces/drawing/picture_faults.h"
#include "../faces/drawing/screen_colours.h"
#include "../faces/drawing/smaller_copies.h"
#include "../glass/behind_glass.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <random>
#include <vector>

namespace
{
	// never destroyed: the game may still show them while it exits
	std::map<const ColourChoice*, FacelessPictures*>& s_ofSettings = *new std::map<const ColourChoice*, FacelessPictures*>;
	std::vector<FacelessPictures*>& s_all = *new std::vector<FacelessPictures*>;

	constexpr int kSize = face::kPictureSize / 4;     // nothing in them is finer than that
	constexpr int kLevels = face::kPictureLevels - 2;

	// Snow: short grey streaks, and a brighter band somewhere across the picture.
	constexpr unsigned kSnowSeed = 977;               // each picture has its own, but always the same
	constexpr double kBandLight = 0.35;               // so much brighter is its middle
	constexpr double kBandWidth = 18;                 // and at so many rows from there it has got weaker
	constexpr double kRowLight = 0.12;                // rows differ by as much
	constexpr double kBrightestSnow = 127;

	// How bright a row of snow is.
	double LightOfRow(int row, double band, int size, std::mt19937& random)
	{
		const double fromBand = fabs(row - band);
		const double nearest = (std::min)(fromBand, size - fromBand);  // the band goes on over the edge
		const double byChance = static_cast<int>(random() % 100) / 50.0 - 1;
		return 1 + kBandLight * exp(-nearest / kBandWidth) + kRowLight * byChance;
	}

	void DrawSnow(int which, int size, uint32_t* picture, const face::ScreenColour& colour)
	{
		const face::GreysInColour colours(colour);
		std::mt19937 random(kSnowSeed + which);
		const double band = random() % size;
		for (int row = 0; row < size; ++row)
		{
			const double light = LightOfRow(row, band, size, random);
			int grey = 60;
			for (int x = 0; x < size; ++x)
			{
				if (random() % 5 < 3)  // else the streak goes on
				{
					const int chance = static_cast<int>(random() % 1000);
					grey = 6 + chance * chance / 8200;  // dark ones are more frequent
				}
				const uint32_t shade = static_cast<uint32_t>((std::min)(kBrightestSnow, grey * light));
				const uint32_t blue = (std::min)(static_cast<uint32_t>(kBrightestSnow), shade + shade / 16);
				picture[static_cast<size_t>(row) * size + x] =
					colour.isUsual ? 0xFF000000 | shade << 16 | shade << 8 | blue : colours.At(shade);
			}
		}
	}
}

FacelessPictures& FacelessPicturesFor(const ColourChoice& setting)
{
	FacelessPictures*& pictures = s_ofSettings[&setting];
	if (!pictures)
	{
		pictures = new FacelessPictures;
		s_all.push_back(pictures);
	}
	pictures->SetColour(ScreenColourOf(setting));
	return *pictures;
}

const std::vector<FacelessPictures*>& AllFacelessPictures()
{
	return s_all;
}

void FacelessPictures::SetColour(const face::ScreenColour& colour)
{
	if (colour == colour_)
		return;
	colour_ = colour;
	MakeAgain();
}

void FacelessPictures::MakeNext()
{
	if (AreReady())
		return;
	std::vector<uint8_t> picture(static_cast<size_t>(kSize) * kSize * face::kBytesPerPoint);
	Draw(made_, kSize, reinterpret_cast<uint32_t*>(picture.data()), colour_);
	std::vector<uint8_t> behindGlass(face::BytesWithCopies(kSize));
	crt_glass::PutBehindGlass(picture, behindGlass.data(), kSize, kSize, crt_glass::kRobotScreen);
	face::MakeSmallerCopies(behindGlass.data(), kSize);
	ScreenTexture& texture = textures_[made_];
	texture.SetName("shared");
	if (!texture.EnsureSize(kSize, kSize, kLevels))
		return;
	texture.Upload(behindGlass);
	++made_;
}

void FacelessPictures::Draw(int which, int size, uint32_t* picture, const face::ScreenColour& colour)
{
	if (which < kSnow)
		DrawSnow(which, size, picture, colour);
	else
		face::DrawFacelessScreen(face::kFacelessStep + which - kSnow, size, picture, {1, colour});
}

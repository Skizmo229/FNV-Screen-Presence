// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Draws a picture as a television shows it whose signal is disturbed: it slips aside in bands, rolls through, or drowns
// in static. jump_glitch.h says when, and how badly.
#pragma once

#include "pixels.h"

#include <cstdint>

class TornPicture
{
public:
	enum Kind { kSlips, kRolls, kStatic, kKinds };

	// Draws the clean picture into torn. strength: 0 to 1. rolled: how often the picture has run through; only for
	// kRolls.
	void Draw(const PixelBuffer& clean, PixelBuffer& torn, int width, int height, Kind kind, float strength,
	          float rolled);

private:
	// Some rows, one below the other, that are disturbed in the same way.
	struct Band
	{
		int rows = 0;
		int aside = 0;     // so many pixels are pushed out on the left and come in again on the right
		float light = 1;   // how bright the picture is
		float snow = 0;    // how much static lies over it, 0 to 1
	};

	Band NextBand(int width, int height, Kind kind, float strength);
	void MixWithStatic(uint8_t* row, int width, float light, float snow);
	void MakeGrain();
	uint32_t Random();
	float RandomBetween(float from, float to);

	PixelBuffer grain_;  // static, made once; each row takes another piece of it
	uint32_t random_ = 1;
};

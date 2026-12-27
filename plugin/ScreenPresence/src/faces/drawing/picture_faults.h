// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What goes wrong with a picture on an old television: it tears while it changes its colour, it slips, and it shrinks
// to a line and a dot when the screen goes off.
#pragma once

#include "../pose.h"

#include <cstdint>
#include <vector>

namespace face
{
// Whether every row of the picture is where it belongs, with its usual colours.
bool IsFlawless(const PictureState& picture);

// What one row of a faulty picture shows.
struct RowFault
{
	int sourceRow;  // which row of the good picture
	int aside;      // how far that is moved to the right; over the edge it begins anew
	bool red;       // in which colours
	float light;    // how light: 1 is as usual
};
RowFault FaultOfRow(const PictureState& picture, int row);

// Makes a finished picture (BGRX, kPictureSize on each side) lower and brighter, as it is in the first kFacelessStep
// steps of going off. offStep: which of them; brightness: that of the face, 1 is as the game's own picture.
void ShrinkPicture(std::vector<uint8_t>& picture, int offStep, double brightness);

// A screen on which the picture is only a line, that gets shorter, then a dot, then nothing. offStep: kFacelessStep to
// kOffSteps - 1; picture: gets size x size points, BGRX. Any thread.
void DrawFacelessScreen(int offStep, int size, uint32_t* picture, double brightness);
}

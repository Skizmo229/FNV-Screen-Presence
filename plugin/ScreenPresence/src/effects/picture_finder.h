// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Finds the pictures that the game's animations roll: those on the glass of the robots nearby, and those on the big
// screens. PictureRolls takes them over.
#pragma once

#include <cstdint>

struct FoundPicture
{
	uint32_t id;        // of the robot or the big screen that it is on
	void* texturing;    // the property that the animations move (engine/picture_place.h)
	void* material;     // where they write the light of a robot's glass; null for a big screen (big_screen_light.h)
	bool isOnBigScreen;
	bool isFace;        // the picture that this mod draws; on a big screen others lie on top of it, or below
};

constexpr int kMostPictures = 64;

// Lists the pictures that are here now. Returns how many; negative if the game's memory couldn't be read, which says
// nothing about what is there.
int FindPictures(FoundPicture (&found)[kMostPictures]);

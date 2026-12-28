// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Pictures that show no face, which all robots share: snow, and a television that has gone off (a line, a dot, dark
// glass). A robot shows them while it gets another face (face_changes.h) and when it is dead (robot_group.h). Each
// kind of robot can have screens of another colour, and has a set of its own.
#pragma once

#include "../faces/face_limits.h"
#include "../faces/face_look.h"
#include "../screens/screen_texture.h"
#include "../settings/config.h"

#include <cstdint>
#include <vector>

class FacelessPictures
{
public:
	// First come the pictures of snow, then those of a screen that goes off, from face::kFacelessStep on.
	static constexpr int kSnow = 4;
	static constexpr int kPictures = kSnow + face::kOffSteps - face::kFacelessStep;

	// Makes one picture that is still missing. To be called in every frame in which they may be needed soon: one at a
	// time, so that no frame has to wait long.
	void MakeNext();

	// Whether all of them are there.
	bool AreReady() const { return made_ == kPictures; }

	// The glass in front of them has been changed, or the colour: they are made again, one by one.
	void MakeAgain() { made_ = 0; }
	void SetColour(const face::ScreenColour& colour);
	const face::ScreenColour& Colour() const { return colour_; }

	// The texture of picture 0 to kPictures - 1; null if it has never been made.
	IDirect3DTexture9* At(int which) const { return textures_[which].Texture(); }

	// A picture of snow; any number from 0 on.
	IDirect3DTexture9* Snow(int which) const { return At(which % kSnow); }

	// The screen in this step of going off, face::kFacelessStep to face::kOffSteps - 1.
	IDirect3DTexture9* Off(int offStep) const { return At(OffPicture(offStep)); }

	// Which picture that is.
	static constexpr int OffPicture(int offStep) { return kSnow + offStep - face::kFacelessStep; }

	// Draws picture 0 to kPictures - 1 without the glass: size x size points, 0xFFRRGGBB. Any thread.
	static void Draw(int which, int size, uint32_t* picture, const face::ScreenColour& colour);

private:
	face::ScreenColour colour_;
	ScreenTexture textures_[kPictures];
	int made_ = 0;
};

// Those of the kind of robot that has this setting (one of g_config), in the colour that it has now.
FacelessPictures& FacelessPicturesFor(const ColourChoice& setting);

// All that have been needed so far.
const std::vector<FacelessPictures*>& AllFacelessPictures();

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Draws faces with the plugin's own code, so that a test can compare what a robot shows with what it could show.
#pragma once

#include "faces/drawing/face_drawing.h"
#include "shared/picture.h"

#include <string>
#include <vector>

// Pictures of robots' screens are compared at half their size: so many points on each side.
constexpr int kSeenSize = face::kPictureSize / 2;

class FaceArtist
{
public:
	// faceFile: one of those beside the program. Throws a std::runtime_error if it can't be used.
	explicit FaceArtist(const std::wstring& faceFile, const face::FaceLook& look = {});

	const face::Manners& Manners() const { return *drawing_.Face().manners; }
	face::FaceDrawing& Drawing() { return drawing_; }

	// A robot's screen: half as large as it is drawn, or a quarter.
	Picture Draw(const face::Pose& pose) { return Level(pose, 1); }
	Picture DrawSmall(const face::Pose& pose) { return Level(pose, 2); }

	// The big screen in the penthouse, half as large as it is drawn.
	Picture DrawBigScreen(const face::Pose& pose);

private:
	Picture Level(const face::Pose& pose, int level);

	face::FaceDrawing drawing_;
	std::vector<uint8_t> points_;
};

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The small screens beside Mr. House in the penthouse: security cameras. In the game they are one still picture; here
// the cameras turn slowly, their pictures flicker, and now and then two screens change to each other's camera.
//
// This is the part on the game's thread: it notices when the player is there, puts the pictures in the place of the
// game's, and gives everything back. They are drawn on another thread, see cameras/camera_worker.h.
//
// The game shows the same picture a second time, as the glow of the screens, a little lighter: both are replaced. Its
// animations move the pictures on the glass to change the cameras; as long as ours are there, they don't.
#pragma once

#include "../effects/camera_pictures.h"
#include "cameras/camera_worker.h"
#include "screen_texture.h"

#include <cstdint>
#include <vector>

class SecurityCameras
{
public:
	SecurityCameras();

	// Once per frame.
	void Frame();

	// Stops the cameras and gives the game its own pictures back. why: for the log.
	void Leave(const char* why);

private:
	void LookForConsole(double now);
	void TakePicture();
	void ShowPictures(double now);
	static void Upload(ScreenTexture& texture, int part, const std::vector<uint32_t>& points);

	CameraWorker worker_;
	ScreenTexture picture_{"cameras"};
	ScreenTexture glow_{"cameras' glow"};
	CameraPictures placesOfPictures_;  // holds them still
	uint32_t partsThere_ = 0;          // which parts have been filled; bit 0 = the first of kScreenPlaces
	bool isUnusable_ = false;          // the file can't be used; it isn't tried again
	double lookAt_ = 0;
	double hereAt_ = -99;              // when the console was near last
	double applyAt_ = 0;
};

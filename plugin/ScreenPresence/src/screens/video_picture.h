// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The last piece of the way from a video to a screen of the game: takes the pictures of a player
// (video/clip_player.h), lays the curved glass over them if the screen has one (glass/glass_worker.h), and puts them in
// the place of the game's picture (screen_texture.h). house_screen.h and video_screen.h own one each, and decide what
// is played.
#pragma once

#include "../glass/glass_worker.h"
#include "../video/clip_player.h"
#include "screen_texture.h"

#include <optional>
#include <string>

class VideoPicture
{
public:
	// Which part of the game's picture the video takes.
	enum class Part
	{
		kWhole,
		kRightHalf,  // the left half stays as the game has it
	};

	// The curved glass in front of a picture.
	struct Glass
	{
		crt_glass::Kind kind;
		std::optional<crt_glass::View> newView;  // nothing: it is seen as in the frame before
	};

	// name: for the log.
	explicit VideoPicture(const char* name, Part part = Part::kWhole) : texture_(name), part_(part) {}

	// Which picture of the game it replaces, see ScreenTexture::SetFile.
	void SetFile(const std::string& file) { texture_.SetFile(file); }
	const std::string& File() const { return texture_.File(); }

	// Whether the game has that picture in memory now.
	bool IsLoaded() const { return texture_.IsLoaded(); }

	// Once per frame, after the player's Tick(). isNew: what that has returned. glass: nothing if the screen has none.
	// Returns null if all is well; else why there is nothing to show any more, for the log: then the caller has to give
	// the screen back.
	const char* Show(const ClipPlayer& player, bool isNew, const std::optional<Glass>& glass);

	// Gives the game its own picture back. Our texture is kept for the next video.
	void GiveBack();

	// The same, and gives back our texture as well.
	void Free();

	// Whether any picture has been shown since ResetCounters(), and how long it took on average to fill the texture.
	bool HasPicture() const { return texture_.HasPicture(); }
	double AverageUploadMs() const { return texture_.AverageUploadMs(); }
	void ResetCounters() { texture_.ResetCounters(); }

private:
	bool LayGlassOver(const ClipPlayer& player, bool isNew, const Glass& glass);
	bool Fill(const PixelBuffer& pixels, UINT width, UINT height, UINT levels);
	bool FillRightHalf(const PixelBuffer& pixels, UINT width, UINT height);

	ScreenTexture texture_;
	Part part_;
	bool hasLeftHalf_ = false;  // the texture has the game's picture in its left half
	crt_glass::GlassWorker glassWorker_;
	PixelBuffer behindGlass_;
};

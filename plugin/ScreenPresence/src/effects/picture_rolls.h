// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The pictures on the robots' screens and on the big ones roll, and the light of the robots' glass drops.
//
// In the game's own idle animations a robot's whole picture rolls up and down and is squashed for a moment, with a
// crackle, every seven seconds or so, and the light of the glass drops by up to 30 %. Robots that have come into sight
// together do it all in the same moment. Here the animations get something of ours to write into, so the game goes on,
// but nothing of it is seen or heard; instead, each robot's picture rolls or loses its light when it is that robot's
// turn (random_glitches.h). With OriginalGlitches=1 the game's own is seen, just as it is. What belongs to a movement,
// such as a hit on the head, is always shown, unless HitRolls=0. On the big screens the game's own rolls are seen, and
// only how often is up to us (BigScreenRolls, BigScreenRollEvery).
//
// Where the plugin draws a face behind the curved glass, the roll is handed to the drawing, and the picture on the part
// stays where it is: the glass is painted on it and would roll along (seen in the game).
//
// PictureRolls is the list of the pictures that are here; rolling_picture.h says what happens to each. All times are in
// seconds.
#pragma once

#include "../glass/picture_view.h"
#include "look_timer.h"
#include "picture_finder.h"
#include "rolling_picture.h"
#include "stand_in_pool.h"

#include <cstddef>
#include <cstdint>

class PictureRolls
{
public:
	// Every frame, before the game moves its animations on.
	void Frame(double now);

	// The game has everything back as it made it. why: for the log.
	void Leave(const char* why);

	// For whoever draws the picture of this robot or big screen, in every frame: how the picture rolls now goes into
	// the view. As long as this is called, it doesn't roll on the glass as well.
	void RollInDrawing(uint32_t id, double now, crt_glass::View& view);

	// The game crackles on this robot. Whether that isn't to be heard, because what belongs to it isn't seen.
	bool HidesGameRoll(uint32_t robot, double now);

	// The light of this robot's glass belongs to somebody else from now on (death_screen.h), and no longer.
	void ReleaseLight(uint32_t robot);
	void AllowLight(uint32_t robot);

	// The robot whose screen shows the picture from this file; 0 if none is near.
	uint32_t RobotShowing(const char* file) const;

	// How many pictures are taken from the game now.
	size_t Count() const { return pictures_.Count(); }

private:
	void NoticeSettings(double now);
	void Look(double now);
	RollingPicture* PictureOf(const FoundPicture& found, double now);
	void CareForLight(RollingPicture& picture, void* material);
	void Drop(size_t index);

	StandInPool<RollingPicture> pictures_;
	LookTimer lookTimer_;
	int bigScreenRollEvery_ = 0;  // the setting with which the next rolls are planned
	BigScreenRollCounts bigScreenRolls_;
};

extern PictureRolls g_pictureRolls;

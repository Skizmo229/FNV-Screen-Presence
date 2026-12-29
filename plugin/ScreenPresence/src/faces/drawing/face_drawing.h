// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Makes the picture of a face from the parts in its file, as a pose says. First the head is put together upright; then
// the picture is made row by row: the wall, the head leaning over it, the neckerchief, the smoke, the grain of the
// paper, and at last the colours. The curved glass in front of it is a step of its own, because that changes more
// often: it has to follow the player.
//
// Pictures are BGRX, and have their smaller copies behind them once the glass is in front. A drawing takes a few
// milliseconds, so in the game a FacePainter does it on a thread of its own.
#pragma once

#include "../../glass/picture_view.h"
#include "../face_file.h"
#include "../face_look.h"
#include "../pose.h"
#include "face_colours.h"
#include "neckerchief.h"
#include "smoke_drawing.h"
#include "sprite_painting.h"

#include <cstdint>
#include <string>
#include <vector>

namespace face
{
// Not for two threads at once: it keeps what it is drawing.
class FaceDrawing
{
public:
	// Reads the file of a face; has to come first, and once. False if the file can't be used.
	bool Load(const std::wstring& path, const FaceLook& look = {});

	// What the file holds; it never changes after Load.
	const FaceFile& Face() const { return face_; }

	// ---- the screen of a robot: kPictureSize points on each side, kPictureLevels pictures

	// The finished picture, seen right from the front, with its smaller copies.
	void Draw(const Pose& pose, std::vector<uint8_t>& seen);

	// The picture as it is behind the glass, without smaller copies.
	void DrawBehindGlass(const Pose& pose, std::vector<uint8_t>& picture);

	// That picture as it is seen through the glass, with the smaller copies. view: from where.
	static void PutGlassInFront(const std::vector<uint8_t>& picture, const crt_glass::View& view,
	                            std::vector<uint8_t>& seen);

	// ---- the big screen in the penthouse (big_screen_drawing.h), if the face has one: Face().bigScreen says its size

	void DrawBigScreen(const Pose& pose, std::vector<uint8_t>& seen);
	void DrawBigScreenBehindGlass(const Pose& pose, std::vector<uint8_t>& picture);
	void PutBigGlassInFront(const std::vector<uint8_t>& picture, const crt_glass::View& view,
	                        std::vector<uint8_t>& seen) const;

	// ---- for the finished drawings of robots that aren't drawn live

	// Gives a pose the smoke that he has after he held still for a while. secondsAhead: where in its swaying that is.
	void HoldStill(Pose& pose, double secondsAhead) const;

	// Only the smoke of a pose.
	void DrawPuff(const Pose& pose, SmokePuff& puff);

	// The colour of a brightness from 0 to 255: 0xFFRRGGBB.
	uint32_t ColourOf(int brightness, bool isRed) const
	{
		return colours_.Table(isRed)[brightness * kTonesPerBrightness];
	}

private:
	bool MeasureHead();

	void PutHeadTogether(const Pose& pose);
	void PutVictorTogether(const Pose& pose);
	void PutJaneTogether(const Pose& pose);
	void PutMarilynTogether(const Pose& pose);
	void PutPoliceTogether(const Pose& pose);
	void PutArmyTogether(const Pose& pose);
	void PutCommonTogether(const Pose& pose);
	void LayBothBrows(const Brows& brows);
	void LayCigarette(const Pose& pose);

	void DrawRows(const Pose& pose, uint32_t* picture);

	FaceFile face_;
	FaceLook look_;
	FaceColours colours_;
	Canvas upright_;  // his head, before it leans
	Neckerchief neckerchief_;
	SmokeDrawing smoke_;
	std::vector<uint8_t> behindGlass_;
};
}

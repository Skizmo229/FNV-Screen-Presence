// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Moving smoke for the robots of a group that aren't drawn live. The nearest of them get a texture of their own each:
// the finished drawing that the robot shows now, with the smoke of the loop over it (smoke_loop.h). Only the part with
// the smoke is written again, 12.5 times a second. Every robot is at another place in the loop. One that is going to be
// drawn live goes on there where it was, and the other way round, so nobody's smoke jumps.
#pragma once

#include "../faces/face_look.h"
#include "../screens/screen_texture.h"
#include "grouped_robot.h"
#include "smoke_loop.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct ChosenDrawing;

// The texture of one robot.
class SmokeScreen
{
public:
	uint32_t robot = 0;  // whose it is; 0: nobody's

	// Whether there is a texture already.
	bool IsMade() const { return texture_.Texture() != nullptr; }

	// The texture with this drawing and this smoke over it; null if there can't be one. The drawing is known by its
	// place in memory, so it has to stay there until Forget.
	IDirect3DTexture9* Show(const std::vector<uint8_t>& drawing, SmokeLoop& loop, const PlacedSmoke& smoke);

	// That memory is given back: what is drawn next may lie at the same place.
	void Forget() { drawing_ = nullptr; }

	// Gives the texture back.
	void Free();

private:
	ScreenTexture texture_{"smoke"};
	const uint8_t* drawing_ = nullptr;
	PlacedSmoke smoke_;
	RECT smokeArea_{};
};

class GroupSmoke
{
public:
	// Begins to draw the loop for a face. usual: how that robot looks most of the time.
	void Start(const std::wstring& faceFile, const face::FaceLook& look, const face::Pose& usual);

	// Whether there is smoke. Never, if the face has none.
	bool IsReady() const { return loop_.IsReady(); }

	// The loop, for the smoke that stands still.
	SmokeLoop& Loop() { return loop_; }

	// How far ahead the smoke of the next robot that comes into sight should be: as far from the others' as can be.
	double NextAhead();

	// Gives the textures to the robots that are nearest now.
	void Share(GroupedRobots& robots);

	// This robot doesn't need its texture any more.
	static void GiveBack(GroupedRobot& robot);

	// A frame begins.
	void BeginFrame() { hasMadeTexture_ = false; }

	// The texture of a robot, with this drawing and its smoke; null if it has to show the shared drawing.
	IDirect3DTexture9* Show(const GroupedRobot& robot, const ChosenDrawing& chosen, double now);

	// The memory of some drawings is given back.
	void ForgetDrawings();

	// Gives back everything.
	void Free();

private:
	SmokeScreen* FindScreenFor(const GroupedRobot& robot, GroupedRobot* farthest);

	SmokeLoop loop_;
	std::vector<std::unique_ptr<SmokeScreen>> screens_;
	double lastAhead_ = 0;
	bool hasMadeTexture_ = false;  // in this frame: one at a time, or a frame would have to wait
};

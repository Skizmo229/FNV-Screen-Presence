// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The moment in which a script of the game gives a robot another face: the police robots that become soldiers (the
// securitron upgrade), and the one on the Strip on which Victor turns up. In the original the picture just changes.
// Here the screen snows, goes off and comes on again, as if the robot started anew, and snows until the new face can be
// shown.
//
// Whose face a robot has is seen by the name of the picture on its screen. While it changes, the screen has a copy of
// the texture of its own (texture_copies.h), and those who draw the faces leave that robot alone.
#pragma once

#include "../settings/config.h"
#include "texture_copies.h"

#include <cstdint>
#include <vector>

class FaceChanges
{
public:
	// Every frame, before those who draw the faces.
	void Frame(double now);

	// Whether this robot has only snow on its screen now.
	bool IsChanging(uint32_t robot) const;

	// The new face of this robot can be shown: said again and again by whoever draws it, also when nothing changes.
	void NewFaceIsReady(uint32_t robot);

	// Whether this robot has got its new face just now, so that its picture slips for a moment. Says so once.
	bool TakeReturn(uint32_t robot);

	// Whether some robot has got rid of its snow in this frame: then its new face has to take the screen at once, or
	// the game's own picture would be seen for a moment.
	bool IsFaceDue() const { return isFaceDue_; }

	// All who draw faces have had their turn in this frame.
	void EndFrame() { isFaceDue_ = false; }

	// Gives every screen back to the game.
	void Leave();

	// What is seen so many seconds after the change: one of the pictures of FacelessPictures. isVictor: he only turns
	// up on that screen, so there is only snow. robot: not all of them have the same snow at the same time.
	static int PictureAt(double seconds, bool isVictor, uint32_t robot);

private:
	// A robot whose face is changing.
	struct Change
	{
		engine::TextureCopy* copy;
		uint32_t robot;
		void* ref;
		double began;
		const ColourChoice* colour;  // the setting that the snow has its colour from
		bool isVictor = false;       // he comes or leaves
		bool isFaceReady = false;
	};

	// The name of a face, such as "police" for ...\securitron\police_neutral.dds.
	struct FaceName
	{
		char text[24];
	};

	// A robot near the player.
	struct SeenRobot
	{
		uint32_t robot;
		FaceName face;
		double since;  // it has had this face
		double lastSeen;
	};

	struct RobotWithFace
	{
		uint32_t robot;
		void* ref;
		void* screen;
		FaceName face;
		bool isDown;
	};

	struct Return
	{
		uint32_t robot;
		double at;
	};

	static int FindRobots(RobotWithFace* found, int most);
	static bool ReadFaceName(const char* path, FaceName& name);
	void Watch(double now);
	void Notice(const RobotWithFace& found, double now);
	SeenRobot* Seen(uint32_t robot);
	void Begin(const RobotWithFace& found, const FaceName& before, double now);
	bool Continue(Change& change, double now);
	void End(const Change& change, double now);
	static IDirect3DTexture9* TextureAt(const Change& change, double seconds);

	TextureCopies copies_;
	std::vector<Change> changes_;
	std::vector<SeenRobot> seen_;
	std::vector<Return> returns_;
	double watchAt_ = 0;
	int cracklesInFrame_ = 0;
	bool isFaceDue_ = false;
	bool isSwitchedOn_ = false;
};

extern FaceChanges& g_faceChanges;

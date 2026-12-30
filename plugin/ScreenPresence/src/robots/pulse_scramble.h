// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What a pulse weapon does to the screen of a robot: the picture is gone, and there is only snow. Then the face comes
// through for a moment, slipping badly, is lost again, comes through for longer, and at last stays. Another hit begins
// that anew. A robot that is killed by it snows only until its screen goes off.
//
// The snow is laid over whatever the robot shows: its screen gets a copy of the texture that is there
// (texture_copies.h), and that one shows the snow. So it is the same for every robot, whoever draws its face, and those
// don't have to know. For the game's thread.
#pragma once

#include "../settings/config.h"
#include "texture_copies.h"

#include <cstdint>
#include <vector>

class PulseScramble
{
public:
	// Every frame, before those who draw the faces.
	void Frame(double now);

	// Whether the screen of this robot is scrambled now. Nobody else may give it another texture then.
	bool Covers(uint32_t robot) const;

	// Gives every screen back.
	void Leave();

	// What is seen so many seconds after the hit, if all of it takes that long: a picture of snow, any number from 0
	// on, or kFace. robot: not all of them have the same snow at the same time.
	static constexpr int kFace = -1;
	static int PictureAt(double seconds, double allSeconds, uint32_t robot);

private:
	// A robot whose screen is scrambled.
	struct Scrambled
	{
		engine::TextureCopy* copy;
		uint32_t robot;
		void* ref;
		double began;
		double crackledAt;
		const ColourChoice* colour;  // the setting that the snow has its colour from
	};

	// A robot that has just been hit.
	struct Struck
	{
		void* ref;
		void* screen;
		bool isDown;
		const ColourChoice* colour;
	};

	static bool LookAt(uint32_t robot, Struck& struck);
	static bool IsStillThere(const Scrambled& scrambled, bool& isDown);
	void Hit(uint32_t robot, double now);
	bool Continue(Scrambled& scrambled, double now);
	void Crackle(Scrambled& scrambled, double now);

	TextureCopies copies_;
	std::vector<Scrambled> scrambled_;
	std::vector<uint32_t> waiting_;  // hit, but their snow isn't drawn yet
	int cracklesInFrame_ = 0;
};

extern PulseScramble& g_pulseScramble;

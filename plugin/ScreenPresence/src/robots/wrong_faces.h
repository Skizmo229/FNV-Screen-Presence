// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Robots with Victor's picture on their screens, though they aren't Victor: Jane and Marilyn. The game itself never does
// that, but a mod can: "Securitrons On Alert" gives every robot the same screen, with Victor on it, and a script then
// puts the right picture there. Where that script doesn't run, they would have Victor's face, and live like his own.
//
// Here such a screen gets a copy of the texture that is there (texture_copies.h), and that one shows the robot's own
// face. Any other picture stays as it is: somebody has put it there on purpose. And if Victor is put back again and
// again he stays, because the screen would flicker otherwise. For the game's thread.
#pragma once

#include "../engine/game_data.h"
#include "texture_copies.h"

#include <d3d9.h>

#include <cstdint>
#include <vector>

class WrongFaces
{
public:
	// Whether one of these robots is here and shows Victor.
	static bool AreOn(engine::IdList robots);

	// What the robots are to show instead of Victor. who: what the face is called in the log.
	struct OwnFace
	{
		IDirect3DTexture9* picture;
		const char* who;
	};

	// Every frame: those of these robots that show Victor, or did, show their own face.
	void Cover(engine::IdList robots, const OwnFace& face, double now);

	// Gives the screens back.
	void Leave();

	// Every frame, also when there is nothing to cover: lets go of what the game has let go of.
	void Clean() { copies_.Clean(); }

private:
	struct Covered
	{
		uint32_t robot;
		void* ref;
		engine::TextureCopy* copy;
	};

	// The screen of a robot, and the texture on it.
	struct Screen
	{
		void* ref;
		void* shader;
		const void* texture;
		bool showsVictor;
	};

	// How often a robot has been covered since then.
	struct Tries
	{
		uint32_t robot;
		double since;
		int count;
	};

	static bool LookAt(uint32_t robot, Screen& screen);
	void CoverOne(uint32_t robot, const OwnFace& face, double now);
	bool IsWorthATry(uint32_t robot, const OwnFace& face, double now);
	Covered* Find(uint32_t robot);
	void Forget(uint32_t robot);

	TextureCopies copies_;
	std::vector<Covered> covered_;
	std::vector<Tries> tries_;
};

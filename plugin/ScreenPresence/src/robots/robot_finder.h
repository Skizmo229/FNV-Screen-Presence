// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Finds the robots of a group near the player: those that show its picture, or already a copy of it that is ours. So it
// doesn't matter which robots there are, or which script gave them that face.
#pragma once

#include "../engine/actors.h"

#include <cstdint>

class TextureCopies;

// The pictures in the game that stand for the face of a group: the names of their files.
struct GroupPictures
{
	const char* usual;
	const char* alert;  // red; only scripts put it there. "": there is none
};

struct FoundRobot
{
	uint32_t id;
	void* ref;
	void* screen;              // the shader that holds its picture (engine/scene.h)
	float distance;            // from the player
	engine::ActorState state;
	bool hasAlertPicture;      // a script has given it the red one: that counts as a fight
	bool isAlerted;            // something has made it suspicious
};

// Lists the robots with that face, or with one of the copies. Returns how many there are, at most so many; negative if
// that can't be read now. Guarded.
int FindRobots(const GroupPictures& pictures, const TextureCopies& copies, FoundRobot* found, int most);

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Finds things in the game: a record by its id, which of the screens and robots are where the player is, how far away
// they are, and the creatures around the player. A "reference" is a thing in the world: a robot, a screen, the player.
//
// Nothing here is guarded: whoever looks further into what these functions give does that, together with the calls, in
// a function with __try or in Guarded (memory.h). The lists of ids are in game_data.h. 70 units are a metre.
#pragma once

#include "game_data.h"

#include <cstdint>

namespace engine
{
	// The record or reference with this id; null if there is none (any more).
	void* FormById(uint32_t id);

	// The id of a form; 0 for null.
	uint32_t IdOf(const void* form);

	// Whether an id belongs to the record idInFile of an add-on, wherever that add-on is in the load order.
	bool IsFromAddOn(uint32_t id, uint32_t idInFile);

	// The player; null until the game has loaded its data.
	void* Player();

	// The room or the piece of the world in which the player is; null in the main menu and while a game is loaded.
	const void* PlayersCell();

	// Whether the player is anywhere at all, and not in the main menu.
	bool PlayerIsInWorld();

	// The reference with this id if it is loaded in the player's room, or outdoors in the same world; else null.
	void* LoadedHere(uint32_t id);

	// The first of these screens that is loaded here and that no script of the game has switched off for good; null if
	// there is none.
	void* SwitchedOnHere(IdList ids);

	// One of Mr. House's big screens is here, and it is on.
	bool HouseScreenIsOn();

	// The nearest of some references.
	struct Nearest
	{
		uint32_t id = 0;
		float distance = -1;  // from the player; negative if none of them is here

		bool IsHere() const { return distance >= 0; }
	};

	// The nearest of these that is loaded here.
	Nearest NearestOf(IdList ids);

	// The nearest of the dam's screens on which this face is lit (kPart_DamHouse or kPart_DamYesMan in game_data.h).
	Nearest NearestDamScreen(const char* face);

	// How far a reference is from a point in the world (three floats).
	float DistanceTo(const void* ref, const float* point);

	// A creature near the player. All robots are creatures.
	struct NearCreature
	{
		void* ref;
		uint32_t id;
		float distance;
	};
	constexpr int kMostCreatures = 256;
	constexpr float kAnyDistance = 1e9f;

	// Lists the creatures that are in the world within this distance of the player. Returns how many; 0 if the player
	// is nowhere.
	int CreaturesNear(NearCreature (&creatures)[kMostCreatures], float farthest);

	// The reference whose 3D this object is a part of; null if it belongs to none.
	void* OwnerOf(void* object);
}

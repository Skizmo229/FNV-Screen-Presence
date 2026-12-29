// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See references.h.
#include "references.h"

#include "hash_map.h"
#include "memory.h"
#include "scene.h"

#include <cmath>

namespace
{
	using namespace engine;

	constexpr uint32_t kIdInFile = 0x00FFFFFF;  // of an id; the byte above is the place of its file in the load order
	constexpr int kNearLevels = 2;              // the process levels near the player and a little further away
	constexpr uint32_t kMostOnLevel = 2000;     // so many objects of a level are looked at
	constexpr int kMostParents = 200;           // no model is so deep

	const float* PositionOf(const void* ref)
	{
		return &At<float>(ref, kRef_Position);
	}

	void* CellOf(const void* ref)
	{
		return At<void*>(ref, kRef_Cell);
	}

	// Whether a script of the game has switched a screen off for good ("destroyed" it).
	bool IsSwitchedOff(const void* ref)
	{
		return (At<uint32_t>(ref, kForm_Flags) & kFormFlag_Destroyed) != 0;
	}

	float SquaredDistance(const float* from, const float* to)
	{
		float sum = 0;
		for (int axis = 0; axis < 3; ++axis)
		{
			const float along = from[axis] - to[axis];
			sum += along * along;
		}
		return sum;
	}
}

void* engine::FormById(uint32_t id)
{
	void* forms = Global<void*>(kAddr_FormsById);
	return forms ? FindInMap(forms, id) : nullptr;
}

uint32_t engine::IdOf(const void* form)
{
	return form ? At<uint32_t>(form, kForm_Id) : 0;
}

bool engine::IsFromAddOn(uint32_t id, uint32_t idInFile)
{
	return id > kIdInFile && (id & kIdInFile) == idInFile;
}

void* engine::Player()
{
	return Global<void*>(kAddr_Player);
}

const void* engine::PlayersCell()
{
	const void* player = Player();
	return player ? CellOf(player) : nullptr;
}

bool engine::PlayerIsInWorld()
{
	return PlayersCell() != nullptr;
}

void* engine::LoadedHere(uint32_t id)
{
	const void* playersCell = PlayersCell();
	void* ref = playersCell ? FormById(id) : nullptr;
	const void* cell = ref ? CellOf(ref) : nullptr;
	if (!cell)
		return nullptr;
	const void* playersWorld = At<void*>(playersCell, kCell_World);
	const bool sameWorld = playersWorld && At<void*>(cell, kCell_World) == playersWorld;
	if (cell != playersCell && !sameWorld)
		return nullptr;
	return RootOf(ref) ? ref : nullptr;
}

void* engine::SwitchedOnHere(IdList ids)
{
	for (uint32_t id : ids)
	{
		void* ref = LoadedHere(id);
		if (ref && !IsSwitchedOff(ref))
			return ref;
	}
	return nullptr;
}

bool engine::HouseScreenIsOn()
{
	return SwitchedOnHere(kHouseScreens) != nullptr;
}

engine::Nearest engine::NearestOf(IdList ids)
{
	Nearest nearest;
	for (uint32_t id : ids)
	{
		const void* ref = LoadedHere(id);
		if (!ref)
			continue;
		const float distance = DistanceTo(ref, PositionOf(Player()));
		if (!nearest.IsHere() || distance < nearest.distance)
			nearest = {id, distance};
	}
	return nearest;
}

engine::Nearest engine::NearestDamScreen(const char* face)
{
	Nearest nearest;
	for (uint32_t id : kDamScreens)
	{
		void* ref = LoadedHere(id);
		if (!ref)
			continue;
		const float distance = DistanceTo(ref, PositionOf(Player()));
		const bool nearer = !nearest.IsHere() || distance < nearest.distance;
		if (nearer && PartIsLit(ref, face))
			nearest = {id, distance};
	}
	return nearest;
}

float engine::DistanceTo(const void* ref, const float* point)
{
	return sqrtf(SquaredDistance(PositionOf(ref), point));
}

int engine::CreaturesNear(NearCreature (&creatures)[kMostCreatures], float farthest)
{
	if (!PlayerIsInWorld())
		return 0;
	const float* player = PositionOf(Player());
	const void* processes = reinterpret_cast<const void*>(kAddr_ProcessManager);
	void** objects = At<void**>(processes, kProcesses_Objects);
	int count = 0;
	for (int level = 0; level < kNearLevels && objects; ++level)
	{
		const uint32_t begin = At<uint32_t>(processes, kProcesses_Begin + level * sizeof(uint32_t));
		const uint32_t end = At<uint32_t>(processes, kProcesses_End + level * sizeof(uint32_t));
		for (uint32_t i = begin; i < end && i < begin + kMostOnLevel && count < kMostCreatures; ++i)
		{
			void* object = objects[i];
			if (!object || At<uint8_t>(object, kForm_Type) != kFormType_Creature || !CellOf(object))
				continue;
			const float distance = SquaredDistance(PositionOf(object), player);
			if (distance <= farthest * farthest)
				creatures[count++] = {object, IdOf(object), sqrtf(distance)};
		}
	}
	return count;
}

void* engine::OwnerOf(void* object)
{
	for (int i = 0; object && i < kMostParents; ++i)
	{
		void* owner = IsA(object, kVtbl_BSFadeNode) ? At<void*>(object, kFadeNode_Owner) : nullptr;
		if (owner)
			return owner;
		object = At<void*>(object, kNiAVObject_Parent);
	}
	return nullptr;
}

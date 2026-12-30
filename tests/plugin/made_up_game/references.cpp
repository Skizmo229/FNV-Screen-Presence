// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See references.h. The game's functions that belong to actors get the object of the game, which is the beginning of
// the one here.
#include "references.h"

#include "game_memory.h"

#include <algorithm>
#include <iterator>

namespace
{
	const void* g_actorClass[0x100];
	const void* g_processClass[0x100];
	const void* g_valuesClass[16];

	void* __fastcall Null(void*)
	{
		return nullptr;
	}
}

namespace made_up_game
{
	Reference::Reference(uint32_t id, GameObject& room)
	{
		At<uint32_t>(engine::kForm_Id) = id;
		SetType(engine::kFormType_Creature);
		At<void*>(engine::kRef_RenderState) = &renderState_;
		EnterRoom(room);
	}

	void Reference::MoveTo(float east, float north, float up)
	{
		float* position = &At<float>(engine::kRef_Position);
		position[0] = east;
		position[1] = north;
		position[2] = up;
	}

	void Reference::SetDestroyed(bool isDestroyed)
	{
		At<uint32_t>(engine::kForm_Flags) = isDestroyed ? engine::kFormFlag_Destroyed : 0;
	}

	Actor::Actor(uint32_t id, GameObject& room) : Reference(id, room)
	{
		MakeActorClasses();
		At<const void**>(0) = g_actorClass;
		process_.At<const void**>(0) = g_processClass;
		At<void*>(engine::kActor_Process) = &process_;
		At<const void**>(engine::kActor_Values) = g_valuesClass;
	}

	void Actor::SetIdle(GameObject* idle)
	{
		playingIdle_.At<void*>(engine::kPlayingIdle_Form) = idle;
		animations_.At<void*>(engine::kAnimations_Idle) = idle ? &playingIdle_ : nullptr;
	}

	void* __fastcall Actor::AnimationsOf(void* actor)
	{
		return &static_cast<Actor*>(static_cast<GameObject*>(actor))->animations_;
	}

	bool __fastcall Actor::IsAlerted(void* process)
	{
		return static_cast<Process*>(static_cast<GameObject*>(process))->isAlerted;
	}

	float __fastcall Actor::HealthShare(void* actor)
	{
		return static_cast<Actor*>(static_cast<GameObject*>(actor))->health;
	}

	// Of all its values only that one is asked for.
	float __fastcall Actor::ValueOf(void* values, void*, uint32_t code)
	{
		const uintptr_t actor = reinterpret_cast<uintptr_t>(values) - engine::kActor_Values;
		return code == engine::kActorValue_HeadCondition ?
		           static_cast<Actor*>(reinterpret_cast<GameObject*>(actor))->screen * 100 :
		           -1;
	}

	void Actor::MakeActorClasses()
	{
		std::fill(std::begin(g_actorClass), std::end(g_actorClass), Null);
		std::fill(std::begin(g_processClass), std::end(g_processClass), Null);
		std::fill(std::begin(g_valuesClass), std::end(g_valuesClass), Null);
		g_actorClass[engine::kSlot_Ref_Animations] = AnimationsOf;
		g_valuesClass[engine::kSlot_Values_Get] = reinterpret_cast<const void*>(ValueOf);
		g_processClass[engine::kSlot_Process_IsAlerted] = IsAlerted;
		ReplaceFunction(engine::kFunc_Actor_HealthShare, HealthShare);
	}
}

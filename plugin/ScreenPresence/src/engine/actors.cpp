// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See actors.h.
#include "actors.h"

#include "memory.h"
#include "references.h"

#include <algorithm>

bool engine::IsCreature(const void* ref)
{
	return At<uint8_t>(ref, kForm_Type) == kFormType_Creature;
}

engine::ActorState engine::StateOf(const void* actor)
{
	const uint32_t life = At<uint32_t>(actor, kActor_LifeState);
	if (life >= kLifeState_Dying && life <= kLifeState_Unconscious)
		return ActorState::kDown;
	return At<uint8_t>(actor, kActor_InCombat) == 1 ? ActorState::kFighting : ActorState::kCalm;
}

engine::ActorState engine::StateOf(IdList ids)
{
	ActorState state = ActorState::kCalm;
	for (uint32_t id : ids)
	{
		const void* ref = LoadedHere(id);
		if (!ref || !IsCreature(ref))
			continue;
		const ActorState its = StateOf(ref);
		if (its == ActorState::kFighting)
			return its;
		if (its == ActorState::kDown)
			state = its;
	}
	return state;
}

bool engine::IsDown(const void* ref)
{
	return Guarded(false, [ref] { return IsCreature(ref) && StateOf(ref) == ActorState::kDown; });
}

bool engine::IsAlerted(const void* actor)
{
	void* process = At<void*>(actor, kActor_Process);
	return process && Virtual<bool>(process, kSlot_Process_IsAlerted);
}

float engine::HealthOf(void* actor)
{
	return Call<float>(kFunc_Actor_HealthShare, actor);
}

float engine::ScreenConditionOf(void* robot)
{
	constexpr float kWhole = 100;
	const float left = Virtual<float>(&At<uint8_t>(robot, kActor_Values), kSlot_Values_Get, kActorValue_HeadCondition);
	return std::clamp(left / kWhole, 0.0f, 1.0f);
}

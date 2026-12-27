// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See idles.h.
#include "idles.h"

#include "memory.h"
#include "references.h"

namespace
{
	using namespace engine;

	constexpr int kPlayAtOnce = 3;  // as JIP LN NVSE calls it

	// The animations of an actor; null for one that is far away.
	void* AnimationsOf(void* actor)
	{
		const void* process = At<void*>(actor, kActor_Process);
		const bool isNear = process && At<uint32_t>(process, kProcess_Level) == 0;
		return isNear ? Virtual<void*>(actor, kSlot_Ref_Animations) : nullptr;
	}

	// The id of the idle in one of the two places for them.
	uint32_t IdleAt(const void* animations, size_t place)
	{
		const void* idle = At<void*>(animations, place);
		return idle ? IdOf(At<void*>(idle, kPlayingIdle_Form)) : 0;
	}
}

engine::Idles engine::IdlesOn(void* actor)
{
	return Guarded(Idles{}, [actor] {
		Idles idles;
		const void* animations = AnimationsOf(actor);
		if (animations)
		{
			idles.playing = IdleAt(animations, kAnimations_Idle);
			idles.next = IdleAt(animations, kAnimations_NextIdle);
		}
		return idles;
	});
}

uint32_t engine::PickIdle(void* actor)
{
	return Guarded(0u, [actor] {
		void* manager = Global<void*>(kAddr_IdleManager);
		if (!manager || !AnimationsOf(actor))
			return 0u;
		return IdOf(Call<void*, void*, void*>(kFunc_IdleManager_Pick, manager, actor, nullptr));
	});
}

bool engine::PlayIdle(void* actor, uint32_t id, bool stopFirst)
{
	return Guarded(false, [=] {
		void* animations = AnimationsOf(actor);
		void* idle = FormById(id);
		if (!animations || !idle)
			return false;
		if (stopFirst)
			Call<void, int, int>(kFunc_Animations_StopIdle, animations, 1, 0);
		const int group = At<uint8_t>(idle, kIdleForm_Group) & kIdleForm_GroupBits;
		Call<void, void*, void*, int, int>(kFunc_Animations_PlayIdle, animations, idle, actor, group, kPlayAtOnce);
		return true;
	});
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See idle_manager.h.
#include "idle_manager.h"

#include "game_memory.h"

namespace
{
	made_up_game::IdleManager* g_idles = nullptr;
}

namespace made_up_game
{
	IdleManager::IdleManager()
	{
		g_idles = this;
		engine::Global<void*>(engine::kAddr_IdleManager) = &manager_;
		ReplaceFunction(engine::kFunc_IdleManager_Pick, Pick);
		ReplaceFunction(engine::kFunc_Animations_PlayIdle, Play);
		ReplaceFunction(engine::kFunc_Animations_StopIdle, Stop);
	}

	void* __fastcall IdleManager::Pick(void* manager, void*, void* actor, void* target)
	{
		++g_idles->requests.choices;
		g_idles->requests.actor = actor;
		return manager == &g_idles->manager_ && !target ? g_idles->choice : nullptr;
	}

	void __fastcall IdleManager::Play(void* animations, void*, void* idle, void* actor, int group, int when)
	{
		Requests& requests = g_idles->requests;
		++requests.plays;
		requests.animations = animations;
		requests.idle = idle;
		requests.actor = actor;
		requests.group = group;
		requests.when = when;
		if (g_idles->onPlay)
			g_idles->onPlay();
	}

	void __fastcall IdleManager::Stop(void*, void*, int, int)
	{
		++g_idles->requests.stops;
	}
}

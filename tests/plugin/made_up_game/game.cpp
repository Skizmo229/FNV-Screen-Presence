// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See game.h.
#include "game.h"

#include "game_memory.h"
#include "screen_presence.h"

#include <windows.h>

#include <algorithm>

namespace
{
	constexpr uint32_t kPlayerId = 0x14;

	void* ProcessManager()
	{
		return reinterpret_cast<void*>(engine::kAddr_ProcessManager);
	}

	// Where in the list of all objects those of a level are: 0 = near the player.
	void SetRange(int level, uint32_t begin, uint32_t end)
	{
		engine::At<uint32_t>(ProcessManager(), engine::kProcesses_Begin + level * sizeof(uint32_t)) = begin;
		engine::At<uint32_t>(ProcessManager(), engine::kProcesses_End + level * sizeof(uint32_t)) = end;
	}

	void Announce(uint32_t message)
	{
		NVSEMessagingInterface::Message announced = {};
		announced.type = message;
		HandleMessage(&announced);
	}
}

namespace made_up_game
{
	ActorLists::ActorLists()
	{
		Set({});
	}

	void ActorLists::Set(std::initializer_list<GameObject*> nearOnes, std::initializer_list<GameObject*> others)
	{
		Set(std::vector<GameObject*>(nearOnes), std::vector<GameObject*>(others));
	}

	// The game keeps all of them in one array, with something of other levels before and between them.
	void ActorLists::Set(const std::vector<GameObject*>& nearOnes, const std::vector<GameObject*>& others)
	{
		constexpr uint32_t kBefore = 2;
		constexpr uint32_t kBetween = 11;
		const uint32_t nearEnd = kBefore + static_cast<uint32_t>(nearOnes.size());
		const uint32_t othersBegin = nearEnd + kBetween;
		const uint32_t othersEnd = othersBegin + static_cast<uint32_t>(others.size());
		objects_.assign(othersEnd, nullptr);
		std::copy(nearOnes.begin(), nearOnes.end(), objects_.begin() + kBefore);
		std::copy(others.begin(), others.end(), objects_.begin() + othersBegin);
		engine::At<void**>(ProcessManager(), engine::kProcesses_Objects) = objects_.data();
		SetRange(0, kBefore, nearEnd);
		SetRange(1, othersBegin, othersEnd);
	}

	void ActorLists::Replace(const GameObject& actor, GameObject* other)
	{
		std::replace(objects_.begin(), objects_.end(), static_cast<void*>(const_cast<GameObject*>(&actor)),
		             static_cast<void*>(other));
	}

	void ActorLists::FillGap(GameObject& actor)
	{
		constexpr size_t kBefore = 2;
		const auto gap = std::find(objects_.begin() + kBefore, objects_.end(), nullptr);
		if (gap != objects_.end())
			*gap = &actor;
	}

	GameBasis::GameBasis()
	{
		CheckGameMemory();
		MakeClasses();
		InitializeCriticalSection(&engine::Global<CRITICAL_SECTION>(engine::kAddr_TextureListLock));
	}

	Game::Game() : player(kPlayerId, room), forms(&formTable_)
	{
		player.SetType(0);
		engine::Global<void*>(engine::kAddr_Player) = &player;
		engine::Global<void*>(engine::kAddr_FormsById) = &formTable_;
	}

	void Game::AddForm(uint32_t id, GameObject& form)
	{
		form.At<uint32_t>(engine::kForm_Id) = id;
		forms.Put(id, &form);
	}

	void Game::SetConsoleOpen(bool isOpen)
	{
		engine::Global<bool>(engine::kAddr_ConsoleIsOpen) = isOpen;
	}

	void AnnounceLoading()
	{
		Announce(NVSEMessagingInterface::kMessage_PreLoadGame);
	}

	void AnnounceDataLoaded()
	{
		Announce(NVSEMessagingInterface::kMessage_DeferredInit);
	}
}

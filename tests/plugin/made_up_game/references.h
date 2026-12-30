// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Things in the world of the game: the player, screens on walls, and actors, which move by themselves and can fight and
// die. All robots are actors; so are the big screens, which have animations.
//
// 70 units are a metre. East is x, north is y.
#pragma once

#include "game_object.h"

namespace made_up_game
{
	class Reference : public GameObject
	{
	public:
		// room: in which it is. It is a creature until its type is changed, as all robots are.
		Reference(uint32_t id, GameObject& room);

		uint32_t Id() const { return At<uint32_t>(engine::kForm_Id); }

		void MoveTo(float east, float north = 0, float up = 0);
		float East() const { return At<float>(engine::kRef_Position); }

		void EnterRoom(GameObject& room) { At<void*>(engine::kRef_Cell) = &room; }

		// The root of its 3D; null: it isn't loaded.
		void SetModel(GameObject* root) { renderState_.At<void*>(engine::kRenderState_Root) = root; }

		// A script of the game has switched it off for good, or on again.
		void SetDestroyed(bool isDestroyed);

		void SetType(uint8_t formType) { At<uint8_t>(engine::kForm_Type) = formType; }

	private:
		GameObject renderState_;
	};

	// Whether an actor lives, by the numbers of the game.
	enum class LifeState : uint32_t
	{
		kAlive = 0,
		kDying = engine::kLifeState_Dying,
		kDead = 2
	};

	class Actor : public Reference
	{
	public:
		float health = 1;  // how much of its life is left, 0 to 1
		float screen = 1;  // and of its head, which is the screen of a robot

		// It is near the player, as far as the game's own work is concerned, and has animations.
		Actor(uint32_t id, GameObject& room);

		void SetFighting(bool fights) { At<uint8_t>(engine::kActor_InCombat) = fights; }
		void SetLifeState(LifeState state) { At<LifeState>(engine::kActor_LifeState) = state; }

		// Something has made it suspicious.
		void SetAlerted(bool isAlerted) { process_.isAlerted = isAlerted; }

		// How far away it is for the game: 0 = near, from 1 on it has no animations.
		void SetProcessLevel(uint32_t level) { process_.At<uint32_t>(engine::kProcess_Level) = level; }

		// It is so far away that the game doesn't work out anything for it.
		void RemoveProcess() { At<void*>(engine::kActor_Process) = nullptr; }

		// Which idle movement plays on it (a form); null: none.
		void SetIdle(GameObject* idle);

		const GameObject& Animations() const { return animations_; }

	private:
		struct Process : GameObject
		{
			bool isAlerted = false;
		};

		static void* __fastcall AnimationsOf(void* actor);
		static bool __fastcall IsAlerted(void* process);
		static float __fastcall HealthShare(void* actor);
		static float __fastcall ValueOf(void* values, void*, uint32_t code);
		static void MakeActorClasses();

		Process process_;
		GameObject animations_;
		GameObject playingIdle_;
	};
}

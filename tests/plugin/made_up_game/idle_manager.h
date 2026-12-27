// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The part of the game that chooses and plays idle movements. On the big screens they decide which face is seen. A test
// says what the game would choose, and what happens when the plugin has an idle played.
#pragma once

#include "game_object.h"

#include <functional>

namespace made_up_game
{
	class IdleManager
	{
	public:
		// What the plugin has asked the game for.
		struct Requests
		{
			int choices = 0;  // which idle it would play now
			int plays = 0;
			int stops = 0;
			// of the last one that was played:
			const void* actor = nullptr;
			const void* idle = nullptr;
			const void* animations = nullptr;
			int group = -1;
			int when = -1;  // 3 = at once
		};

		IdleManager();

		// Which idle (a form) the game would choose now; null: none.
		GameObject* choice = nullptr;

		// Called when one is played.
		std::function<void()> onPlay;

		Requests requests;

	private:
		static void* __fastcall Pick(void* manager, void*, void* actor, void* target);
		static void __fastcall Play(void* animations, void*, void* idle, void* actor, int group, int when);
		static void __fastcall Stop(void*, void*, int, int);

		GameObject manager_;
	};
}

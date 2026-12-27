// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The made-up game: everything of it that is there in every test. It is empty at first; a test puts robots and screens
// into it (robot.h, references.h), and textures if it looks at pictures (graphics.h). Then it lets frames pass
// (made_up_time.h) and looks at what the plugin has done.
//
// There can only be one in a program, because it lies at fixed addresses.
#pragma once

#include "audio.h"
#include "game_object.h"
#include "hash_table.h"
#include "references.h"

#include <initializer_list>
#include <vector>

namespace made_up_game
{
	// The game's lists of everything that moves: those near the player, and those further away.
	class ActorLists
	{
	public:
		ActorLists();

		void Set(std::initializer_list<GameObject*> nearOnes, std::initializer_list<GameObject*> others = {});
		void Set(const std::vector<GameObject*>& nearOnes, const std::vector<GameObject*>& others);

		// It isn't in the lists any more; a gap stays. Or another object is in its place.
		void Replace(const GameObject& actor, GameObject* other = nullptr);

		// Puts something into the first gap.
		void FillGap(GameObject& actor);

	private:
		std::vector<void*> objects_;
	};

	// What has to be there before anything else.
	struct GameBasis
	{
		// Throws a std::runtime_error if this program can't be the game.
		GameBasis();
	};

	class Game : private GameBasis
	{
		GameObject formTable_;  // comes before `forms`, which writes into it

	public:
		Game();

		GameObject room;  // where the player is, and everything else
		Reference player;
		HashTable forms;  // by their ids
		ActorLists actors;
		AudioManager audio;

		// Puts something into the game's table of forms.
		void Add(Reference& reference) { forms.Put(reference.Id(), &reference); }

		// The same for a record that isn't in the world.
		void AddForm(uint32_t id, GameObject& form);

		// The console is open: the game is paused.
		void SetConsoleOpen(bool isOpen);
	};

	// Tells the plugin what xNVSE tells it: a save is about to be loaded, the game has loaded its data.
	void AnnounceLoading();
	void AnnounceDataLoaded();
}

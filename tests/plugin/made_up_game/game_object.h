// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// An object of the game, as far as the plugin looks at it: memory full of zeros, in which the members have their
// places. The names of the offsets are in src/engine/fallout_nv_1_4_0_525.h.
#pragma once

#include "engine/memory.h"

#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace made_up_game
{
	struct GameObject
	{
		uint8_t bytes[0x300] = {};  // the plugin reads nothing that is further on in an object

		GameObject() = default;
		GameObject(const GameObject&) = delete;  // others know its address
		GameObject& operator=(const GameObject&) = delete;

		// The member at this offset. Throws a std::out_of_range if it doesn't fit into the memory.
		template <typename Member>
		Member& At(size_t offset)
		{
			CheckRange(offset + sizeof(Member));
			return engine::At<Member>(bytes, offset);
		}
		template <typename Member>
		const Member& At(size_t offset) const
		{
			CheckRange(offset + sizeof(Member));
			return engine::At<Member>(bytes, offset);
		}

		uint32_t& Class() { return At<uint32_t>(0); }

	private:
		static void CheckRange(size_t end)
		{
			if (end > sizeof(bytes))
				throw std::out_of_range("an object of the made-up game is too small for one of its members");
		}
	};

	// An object of the game's engine for 3D, sound and textures (NiObject): it has a class, and counts who holds it.
	struct NiObject : GameObject
	{
		explicit NiObject(uint32_t virtualTable)
		{
			Class() = virtualTable;
			Holders() = 1;
		}

		uint32_t& Holders() { return At<uint32_t>(engine::kNiObject_References); }
	};

	// Fills in the virtual tables of these classes at the game's addresses, as far as the plugin calls them.
	void MakeClasses();

	// How many objects have been freed since the last call because nobody held them any more. Freeing one does nothing
	// else here.
	int TakeFreedObjects();
}

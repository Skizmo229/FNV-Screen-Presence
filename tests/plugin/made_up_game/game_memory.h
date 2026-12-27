// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The memory in which the game would be. The plugin knows the game by addresses: of its variables, of its classes, of
// some functions (src/engine/fallout_nv_1_4_0_525.h). A test program lies where the game does, at 0x400000, and keeps
// those addresses free: the variables are zero until a test fills them in, and functions of the tests stand in for
// those of the game.
//
// Whoever wants to make up another piece of the game writes to engine::Global<Type>(address), and gives the objects
// that belong there the members that the plugin reads.
#pragma once

#include <cstdint>

namespace made_up_game
{
	// Throws a std::runtime_error if something else of this program is at the game's addresses.
	void CheckGameMemory();

	// Whoever calls the game's function at this address calls ours from now on. A member function of the game is a
	// __fastcall here: the object comes first, then, if there are more parameters, one that isn't used, then the rest.
	void ReplaceFunction(uintptr_t address, const void* ours);
}

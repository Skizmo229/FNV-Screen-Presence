// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See game_memory.h. The program is linked for a fixed address (build.ps1). Its sections lie one behind the other:
// first the room for the game's code (room_for_game_code.asm), then the program's own code and constants, then its
// variables, among them the array below. Between the two there is no address that the plugin uses.
#include "game_memory.h"

#include "engine/fallout_nv_1_4_0_525.h"

#include <windows.h>

#include <cstring>
#include <stdexcept>

extern "C" uint8_t g_roomForGameCode[];

namespace
{
	constexpr uintptr_t kRoomForCodeEnd = 0x499000;  // as large as in the .asm

	uint8_t g_roomForGameData[0xE80000];

	// The first and the last address that has to be in there.
	constexpr uintptr_t kFirstOfData = engine::kFunc_IdleManager_Pick;
	constexpr uintptr_t kLastOfData = 0x1200000;

	bool IsRoomForCode(uintptr_t address)
	{
		return address >= reinterpret_cast<uintptr_t>(g_roomForGameCode) && address < kRoomForCodeEnd;
	}

	bool IsRoomForData(uintptr_t address)
	{
		const uintptr_t begin = reinterpret_cast<uintptr_t>(g_roomForGameData);
		return address >= begin && address < begin + sizeof(g_roomForGameData);
	}
}

void made_up_game::CheckGameMemory()
{
	if (!IsRoomForCode(engine::kFunc_Animations_PlayIdle) || !IsRoomForCode(engine::kFunc_Animations_StopIdle) ||
	    !IsRoomForData(kFirstOfData) || !IsRoomForData(kLastOfData))
		throw std::runtime_error("the game's addresses aren't free in this program");
}

void made_up_game::ReplaceFunction(uintptr_t address, const void* ours)
{
	constexpr uint8_t kJump = 0xE9;  // followed by how far, counted from behind the instruction
	constexpr size_t kJumpBytes = 5;
	if (!IsRoomForCode(address) && !IsRoomForData(address))
		throw std::runtime_error("this function of the game can't be replaced: its address isn't free");
	uint8_t* place = reinterpret_cast<uint8_t*>(address);
	DWORD before;
	VirtualProtect(place, kJumpBytes, PAGE_EXECUTE_READWRITE, &before);
	const int32_t distance = static_cast<int32_t>(reinterpret_cast<uintptr_t>(ours) - address - kJumpBytes);
	place[0] = kJump;
	memcpy(place + 1, &distance, sizeof(distance));
}

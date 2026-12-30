// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The few ways in which this plugin touches the game's memory: reading a member, asking for a class, calling a
// function, holding an object. The game's objects are void* here; the offsets are in fallout_nv_1_4_0_525.h.
// Everything else in src/engine/ is built on this, and code outside of it calls only Guarded.
#pragma once

#include "fallout_nv_1_4_0_525.h"

#include <windows.h>

namespace engine
{
	// The member that is so many bytes into an object of the game.
	template <typename Member>
	inline Member& At(const void* object, size_t offset)
	{
		return *reinterpret_cast<Member*>(reinterpret_cast<uintptr_t>(object) + offset);
	}

	// The variable of the game at this address.
	template <typename Variable>
	inline Variable& Global(uintptr_t address)
	{
		return *reinterpret_cast<Variable*>(address);
	}

	// Whether an object is of the class with this virtual table, and not of one derived from it. False for null.
	inline bool IsA(const void* object, uint32_t virtualTable)
	{
		return object && At<uint32_t>(object, 0) == virtualTable;
	}

	// The object itself if it is of that class, else null.
	inline void* OnlyIf(void* object, uint32_t virtualTable)
	{
		return IsA(object, virtualTable) ? object : nullptr;
	}

	// Calls a virtual function. The types of the arguments have to be exactly those of the game's function.
	template <typename Result, typename... Arguments>
	inline Result Virtual(void* object, size_t slot, Arguments... arguments)
	{
		using Function = Result(__thiscall*)(void*, Arguments...);
		return reinterpret_cast<Function>(At<void**>(object, 0)[slot])(object, arguments...);
	}

	// Calls a member function of the game. The types of the arguments have to be exactly those of the game's function.
	template <typename Result, typename... Arguments>
	inline Result Call(uintptr_t function, void* object, Arguments... arguments)
	{
		using Function = Result(__thiscall*)(void*, Arguments...);
		return reinterpret_cast<Function>(function)(object, arguments...);
	}

	// What read() returns, or otherwise if it reads memory that isn't there: the game may have freed an object that is
	// looked at. No object with a destructor may be alive in read() at that moment, because it wouldn't be called.
	template <typename Result, typename Read>
	inline Result Guarded(Result otherwise, Read read)
	{
		__try
		{
			return read();
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			return otherwise;
		}
	}

	// The same for something that returns nothing: it ends where it fails.
	template <typename Action>
	inline void Guarded(Action act)
	{
		__try
		{
			act();
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
		}
	}

	// Says that somebody more holds this NiObject, so that the game doesn't free it.
	inline void Hold(void* object)
	{
		InterlockedIncrement(&At<volatile LONG>(object, kNiObject_References));
	}

	// Says that one less holds it. The last one frees it.
	inline void LetGo(void* object)
	{
		if (InterlockedDecrement(&At<volatile LONG>(object, kNiObject_References)) == 0)
			Virtual<void>(object, kSlot_NiObject_Free);
	}
}

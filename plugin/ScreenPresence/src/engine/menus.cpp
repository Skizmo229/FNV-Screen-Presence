// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See menus.h.
#include "menus.h"

#include "memory.h"

namespace
{
	bool IsOpen(size_t menu)
	{
		return engine::At<bool>(reinterpret_cast<const void*>(engine::kAddr_MenuVisibility), menu);
	}
}

bool engine::GamePaused()
{
	return Global<bool>(kAddr_ConsoleIsOpen) || IsOpen(kMenu_Pause);
}

bool engine::InDialogue()
{
	return IsOpen(kMenu_Dialogue);
}

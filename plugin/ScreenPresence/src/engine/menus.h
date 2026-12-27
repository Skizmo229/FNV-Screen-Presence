// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Which menus of the game are open.
#pragma once

namespace engine
{
	// The menu behind Esc or the console is open: the world and all voices stand still.
	bool GamePaused();

	// The player is in a conversation.
	bool InDialogue();
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The game's own messages in the corner of the display.
#pragma once

namespace engine
{
	// Queues a message; it is shown for three seconds, with the game's usual picture beside it.
	void ShowCornerMessage(const char* text);
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Victor's lines in a fight, most of which the original game never plays. A character says the first line of a group
// that fits, unless the lines are marked as "random", and Victor's aren't: in each group only the first one can be
// heard. The unofficial patch YUP sets the marks in its own plugin file. This sets the very same ones for players
// without it, and only in memory, while the game runs.
#pragma once

namespace engine
{
	// Marks his lines, once the game has loaded its data. Returns how many; 0 if another mod has done it already; -1 if
	// something isn't as expected, and then nothing is changed. Not guarded: the records are always there.
	int AllowAllFightLines();
}

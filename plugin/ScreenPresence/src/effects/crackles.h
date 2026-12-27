// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Which of the game's crackling sounds is heard with the next glitch on a screen. sound_effects.h plays them.
#pragma once

// The game has this many of them.
constexpr int kCrackles = 5;

// The next one, 0 to kCrackles - 1: all are heard before one is heard again, whichever screen it is.
int NextCrackle();

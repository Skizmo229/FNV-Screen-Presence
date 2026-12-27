// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The time that everything here is measured with.
#pragma once

#include <windows.h>

#include <atomic>

// A running time in units of 100 nanoseconds, as Media Foundation counts.
LONGLONG Now();

// The same time in seconds.
double NowSeconds();

// The tests set this to a time of their own, in the units of Now(). It stands still between two frames, so what they
// see doesn't depend on how fast the computer is. 0 = the computer's time counts, as in the game.
extern std::atomic<LONGLONG> g_madeUpTime;

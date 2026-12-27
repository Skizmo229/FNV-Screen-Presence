// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See clock.h.
#include "clock.h"

std::atomic<LONGLONG> g_madeUpTime{0};

LONGLONG Now()
{
	if (const LONGLONG madeUp = g_madeUpTime)
		return madeUp;
	LARGE_INTEGER ticks;
	LARGE_INTEGER frequency;
	QueryPerformanceCounter(&ticks);
	QueryPerformanceFrequency(&frequency);
	return static_cast<LONGLONG>(ticks.QuadPart * 10000000.0 / frequency.QuadPart);
}

double NowSeconds()
{
	return Now() / 1e7;
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See glass_tests.h.
#include "glass_tests.h"

#include "shared/stopwatch.h"

#include <windows.h>

#include <algorithm>

double BestMilliseconds(double limit, const std::function<void()>& action)
{
	constexpr int kRounds = 6;
	constexpr int kTimesInARound = 20;
	constexpr DWORD kPauseMs = 250;
	double best = 1e9;
	for (int round = 0; round < kRounds; ++round)
	{
		for (int i = 0; i < kTimesInARound; ++i)
		{
			const Stopwatch stopwatch;
			action();
			best = std::min(best, stopwatch.Milliseconds());
		}
		if (best < limit)
			break;
		Sleep(kPauseMs);
	}
	return best;
}

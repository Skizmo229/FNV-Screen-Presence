// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Times as Windows Media Foundation counts them. Everything that has to do with the videos is timed in this unit,
// because the pictures in them are; Now() in util/clock.h gives the time in it, too.
#pragma once

#include <windows.h>

// A point in time or a length of time, in units of 100 nanoseconds.
using MediaTime = LONGLONG;

constexpr MediaTime kMillisecond = 10'000;
constexpr MediaTime kSecond = 1000 * kMillisecond;

constexpr MediaTime FromMilliseconds(int milliseconds)
{
	return milliseconds * kMillisecond;
}

constexpr MediaTime FromSeconds(double seconds)
{
	return static_cast<MediaTime>(seconds * kSecond);
}

constexpr double ToMilliseconds(MediaTime time)
{
	return time / static_cast<double>(kMillisecond);
}

constexpr double ToSeconds(MediaTime time)
{
	return time / static_cast<double>(kSecond);
}

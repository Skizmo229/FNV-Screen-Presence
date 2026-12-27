// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Measures how long something takes on this computer, whatever the made-up time of a test says.
#pragma once

#include <chrono>

class Stopwatch
{
public:
	// Since it was made.
	double Milliseconds() const
	{
		return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started_).count();
	}

private:
	std::chrono::steady_clock::time_point started_ = std::chrono::steady_clock::now();
};

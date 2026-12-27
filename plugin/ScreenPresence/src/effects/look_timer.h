// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Says when it is time to look again which robots and screens are here. Searching their 3D in every frame would cost
// too much, and four times a second is soon enough.
#pragma once

class LookTimer
{
public:
	// Whether it is time. If so, the next time is a quarter of a second later. now: in seconds.
	bool IsDue(double now);

	// The next time is now.
	void Reset() { nextAt_ = 0; }

private:
	double nextAt_ = 0;
};

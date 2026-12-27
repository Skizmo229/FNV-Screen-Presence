// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Says whether the plugin's threads have something to do. In the game nobody asks: the game's thread takes what is
// ready and goes on. The tests ask after every frame, and let their made-up time stand still until all is done.
//
// Everything that has work done by a thread has a mark of its own. It is set when there is something to do: before the
// thread begins, or together with the order, under the same lock. The thread clears it when it finds nothing more to
// do, before it waits, and at its end.
#pragma once

#include <atomic>

class BusyMark
{
public:
	BusyMark() = default;
	BusyMark(const BusyMark&) = delete;
	BusyMark& operator=(const BusyMark&) = delete;
	~BusyMark() { Set(false); }

	void Set(bool isBusy)
	{
		if (isBusy_.exchange(isBusy) != isBusy)
			busyOnes_ += isBusy ? 1 : -1;
	}

	// Whether any thread has something to do.
	static bool Any() { return busyOnes_ > 0; }

private:
	static inline std::atomic<int> busyOnes_{0};

	std::atomic<bool> isBusy_{false};
};

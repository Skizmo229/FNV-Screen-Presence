// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See made_up_time.h.
#include "made_up_time.h"

#include "screen_presence.h"
#include "shared/checks.h"
#include "shared/stopwatch.h"
#include "util/busy_mark.h"
#include "util/clock.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace
{
	constexpr double kBegin = 1000;
	constexpr double kLongestWaitMs = 60000;
	constexpr double kLongFrameMs = 25;

	double g_time = kBegin;

	void SetPluginTime()
	{
		g_madeUpTime = llround(g_time * 1e7);
	}
}

namespace made_up_game
{
	double TimeNow()
	{
		return g_time;
	}

	void AdvanceTime(double seconds)
	{
		g_time += seconds;
		SetPluginTime();
	}

	void WaitForThreads()
	{
		const Stopwatch waited;
		while (BusyMark::Any())
		{
			if (waited.Milliseconds() > kLongestWaitMs)
				throw std::runtime_error("a thread of the plugin doesn't come to an end");
			Sleep(0);
		}
	}

	Frames::Frames() : Frames(RunFrame)
	{
	}

	void Frames::Run(double seconds)
	{
		for (int left = CountIn(seconds); left > 0; --left)
		{
			DoOne();
			if (afterFrame)
				afterFrame();
			AdvanceTime(kSeconds);
		}
	}

	void Frames::RunUnseen(double seconds)
	{
		for (int left = CountIn(seconds); left > 0; --left)
		{
			DoOne();
			AdvanceTime(kSeconds);
		}
	}

	int Frames::CountIn(double seconds)
	{
		constexpr double kRounding = 1e-6;
		return static_cast<int>(ceil(seconds / kSeconds - kRounding));
	}

	void Frames::DoOne()
	{
		SetPluginTime();
		const Stopwatch duration;
		oneFrame_();
		milliseconds_.push_back(duration.Milliseconds());
		if (milliseconds_.back() > kLongFrameMs)
			Tell("(%.0f ms at %.2f s)", milliseconds_.back(), g_time - kBegin);
		WaitForThreads();
	}

	void Frames::TellDurations()
	{
		if (milliseconds_.empty())
			return;
		std::sort(milliseconds_.begin(), milliseconds_.end());
		const size_t count = milliseconds_.size();
		Tell("time taken from the game per frame: usually %.2f ms, 1 in 20 over %.2f ms, longest %.1f ms",
		     milliseconds_[count / 2], milliseconds_[count * 95 / 100], milliseconds_.back());
	}
}

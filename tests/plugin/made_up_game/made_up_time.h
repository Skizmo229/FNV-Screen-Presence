// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The time of the made-up game. The plugin reads it instead of the computer's (g_madeUpTime in src/util/clock.h). It
// stands still while a frame is worked out and while threads draw for it, and then goes on to the next frame at once.
// So half an hour can pass in a second, and a slow or busy computer sees the same as a fast one.
#pragma once

#include <functional>
#include <utility>
#include <vector>

namespace made_up_game
{
	// The time in seconds, as the plugin has it. It begins with 1000: 0 is "never" for the plugin.
	double TimeNow();
	void AdvanceTime(double seconds);

	// Waits until no thread of the plugin has anything left to do. Throws a std::runtime_error after a minute.
	void WaitForThreads();

	// The frames of the game: RunFrame() again and again, 50 times a second.
	class Frames
	{
	public:
		static constexpr double kSeconds = 0.02;  // from one to the next

		Frames();

		// With only a part of the plugin instead of RunFrame().
		explicit Frames(std::function<void()> oneFrame) : oneFrame_(std::move(oneFrame)) {}

		// Called after every frame, when all its drawings are done: to look at the screens.
		std::function<void()> afterFrame;

		// Lets so much time pass.
		void Run(double seconds);

		// The same without afterFrame, for when nobody may look: the test has just taken away what it looks at.
		void RunUnseen(double seconds);

		// Says how long the plugin has taken for a frame on this computer.
		void TellDurations();

	private:
		static int CountIn(double seconds);
		void DoOne();

		std::function<void()> oneFrame_;
		std::vector<double> milliseconds_;
	};
}

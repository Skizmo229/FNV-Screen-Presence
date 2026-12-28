// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// How Mr. House is slowed down between two sentences. See unit_tests.h.
#include "unit_tests.h"

#include "shared/checks.h"
#include "video/sentence_pause.h"

#include <algorithm>
#include <cstdlib>

namespace
{
	constexpr MediaTime kBegan = 7 * kSecond;
	constexpr MediaTime kVoice = 3 * kSecond;
	constexpr MediaTime kRestsAt = FromMilliseconds(3120);
	constexpr MediaTime kLength = FromMilliseconds(3250);
	constexpr MediaTime kStep = FromMilliseconds(5);

	SentencePause PlanOne()
	{
		SentencePause pause;
		pause.Plan(kBegan, kVoice, kRestsAt, kLength);
		return pause;
	}

	// How fast the clip goes on: 1 = as fast as the video.
	double SpeedAt(const SentencePause& pause, MediaTime now)
	{
		return static_cast<double>(pause.MomentAt(now) - pause.MomentAt(now - kStep)) / kStep;
	}

	// The game takes 1.1 s from one voice to the next, and says so after 0.4 s.
	void AUsualPause()
	{
		constexpr MediaTime kVoiceEnds = kBegan + kVoice;
		constexpr MediaTime kNextVoice = kVoiceEnds + FromMilliseconds(1100);
		SentencePause pause = PlanOne();
		bool announced = false;
		bool onlyForwards = true;
		double fastest = 0;
		double slowest = 1;
		for (MediaTime now = kVoiceEnds - kSecond; now < kNextVoice; now += kStep)
		{
			if (!announced && now >= kVoiceEnds + FromMilliseconds(400))
			{
				pause.Announce(now, kNextVoice);
				announced = true;
			}
			onlyForwards = onlyForwards && pause.MomentAt(now + kStep) >= pause.MomentAt(now);
			fastest = std::max(fastest, SpeedAt(pause, now));
			slowest = std::min(slowest, SpeedAt(pause, now));
		}
		Check(onlyForwards && fastest < 1.1 && slowest < 0.05, "between two sentences he slows down, but never goes back");
		Check(std::abs(pause.MomentAt(kNextVoice) - kLength) < kStep && SpeedAt(pause, kNextVoice - 2 * kStep) > 0.8,
		      "with the next voice he is at the end of the clip, and as fast as it");
		Check(pause.MomentAt(kVoiceEnds - kSecond) == kVoice - kSecond, "while he speaks, the clip plays as it is");
	}

	void APauseAsInTheVideo()
	{
		SentencePause pause = PlanOne();
		pause.Announce(kBegan + kVoice, kBegan + kLength);
		const MediaTime late = kBegan + kLength - FromMilliseconds(60);
		Check(std::abs(pause.MomentAt(late) - (late - kBegan)) < kStep, "if the game doesn't take longer, neither does he");
	}

	void WithoutAPlan()
	{
		SentencePause pause;
		Check(!pause.Planned(), "without a moment to rest there is no pause");
		pause.Plan(kBegan, kVoice, kLength, kLength);
		Check(!pause.Planned(), "nor with one behind the end of the clip");
	}
}

void TestSentencePause()
{
	AUsualPause();
	APauseAsInTheVideo();
	WithoutAPlan();
}

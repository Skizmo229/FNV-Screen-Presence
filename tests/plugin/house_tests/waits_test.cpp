// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What Mr. House's screen shows while nobody talks to him. See house_tests.h.
#include "house_tests.h"

#include "conversation.h"
#include "shared/checks.h"
#include "util/log.h"

#include <cstdlib>
#include <string>

namespace
{
	// It is enough to look at some of the bytes of a picture.
	constexpr size_t kStep = 97;

	// Looks for jumps: how much of the picture changes clearly from one frame to the next. What a video shows on its
	// own while he is silent is far below the limit; while he speaks it isn't, so then nobody looks.
	class JumpWatcher
	{
	public:
		// Begins with what is on the screen now.
		explicit JumpWatcher(Conversation& talk) : talk_(talk), before_(talk.player.Pixels()) {}

		// Lets time go by and looks.
		void Run(double seconds) { talk_.Run(seconds, [this] { LookAtFrame(); }); }

		// Lets time go by without looking.
		void LookAway(double seconds)
		{
			talk_.Run(seconds);
			before_ = talk_.player.Pixels();
		}

		// Whether half a percent of the picture has changed at once.
		bool HasSeenJump() const { return most_ >= before_.size() / kStep / kPartOfAJump; }

		double MostPercent() const { return 100.0 * most_ / (before_.size() / kStep); }

		// What played when the most changed.
		const std::string& Where() const { return where_; }

	private:
		static constexpr int kClearly = 40;  // of 255
		static constexpr size_t kPartOfAJump = 200;  // one in so many of the bytes

		void LookAtFrame()
		{
			const PixelBuffer& now = talk_.player.Pixels();
			size_t changed = 0;
			for (size_t i = 0; i < before_.size(); i += kStep)
				changed += std::abs(before_[i] - now[i]) > kClearly;
			if (changed > most_)
			{
				most_ = changed;
				where_ = Narrow(talk_.player.Current()) + (talk_.player.Changing() ? ", changing pose" : "");
			}
			before_ = now;
		}

		Conversation& talk_;
		PixelBuffer before_;
		size_t most_ = 0;
		std::string where_;
	};

	// The player leaves in the middle of a line, comes back later and talks to him again.
	void ThePlayerLeaves(const std::wstring& clips)
	{
		Conversation talk(clips);
		talk.Say(kLineWithShutEyes, 0.3);
		talk.Run(3);
		talk.EndVoice();
		talk.menuOpen = false;
		talk.Run(1);
		Check(talk.ShowsAnyRest(), "leaving mid-line: mouth closed first");
		talk.Run(15);
		Check(talk.player.Active() && talk.player.Current().empty() && !talk.follower.Engaged(),
		      "then he stops, on his last frame");
		const PixelBuffer lastPicture = talk.player.Pixels();
		talk.Run(5);
		Check(!lastPicture.empty() && lastPicture == talk.player.Pixels(), "and that frame stays on the screen");

		talk.menuOpen = true;
		JumpWatcher watcher(talk);
		talk.Announce(kLineWithShutEyes);
		watcher.Run(0.64);
		talk.StartVoice();
		talk.Run(1);
		Check(talk.Shows(kLineWithShutEyes) && !watcher.HasSeenJump(),
		      "the next conversation starts from that frame, without a jump");

		talk.EndVoice();
		talk.follower.Reset();
		talk.menuOpen = false;
		talk.player.Stop();
		talk.Run(2);
		Check(!talk.player.Active(), "F11 stops the video");
	}

	// How different two pictures are, on average, 0 to 255.
	double MeanDifference(const PixelBuffer& one, const PixelBuffer& other)
	{
		constexpr double kNotTheSameSize = 999;
		if (one.empty() || one.size() != other.size())
			return kNotTheSameSize;
		double sum = 0;
		for (size_t i = 0; i < one.size(); i += kStep)
			sum += std::abs(one[i] - other[i]);
		return sum / (one.size() / kStep);
	}

	// Where his screen is, there is always a video on it.
	void HisRoom(const std::wstring& clips)
	{
		Conversation talk(clips);
		talk.menuOpen = false;
		talk.inHisRoom = true;
		talk.Run(0.3);
		Check(talk.ShowsIdle(), "you come into the room: he is already waiting in his idle");
		const double difference = MeanDifference(talk.player.Library().Still().pixels, talk.player.Pixels());
		Tell("(the screen's own picture and the idle's start differ by %.2f of 255)", difference);
		Check(difference < 2, "and the screen's own picture is the start of that idle");

		const int skippedBefore = talk.player.counts.skipped;
		talk.StandStill(90);
		talk.Run(1);
		Check(talk.ShowsIdle() && talk.player.counts.skipped - skippedBefore < 3,
		      "after a long pause of the game the idle just goes on");

		JumpWatcher watcher(talk);
		talk.menuOpen = true;
		talk.Announce(kLineWithShutEyes);
		watcher.Run(0.5);
		talk.StartVoice();
		watcher.LookAway(talk.VoiceSeconds(kLineWithShutEyes));
		talk.EndVoice();
		talk.menuOpen = false;
		watcher.Run(8);
		Check(talk.ShowsIdle() && !talk.follower.Engaged(), "after the conversation he goes back to the idle");
		Check(!watcher.HasSeenJump(), "all of that without a jump");
		Tell("(at most %.2f %% of the picture changes clearly from one game frame to the next: %s)",
		     watcher.MostPercent(), watcher.Where().c_str());

		talk.player.Stop();
		talk.Run(2);
		Check(talk.ShowsIdle(), "F11 in his room: he goes on waiting");
	}
}

void TestWaits(const std::wstring& clips)
{
	ThePlayerLeaves(clips);
	HisRoom(clips);
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Whether a glitch hides the jumps of Mr. House's videos, and only them. See house_tests.h.
#include "house_tests.h"

#include "conversation.h"
#include "shared/checks.h"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace
{
	// For PlayerTuning::jumpSpeed: how many pixels a second are too fast.
	constexpr double kNothingIsAJump = 1e9;
	constexpr double kEverythingIsAJump = 0;

	// A conversation with the glitches.
	class ConversationWithGlitches : public Conversation
	{
	public:
		explicit ConversationWithGlitches(const std::wstring& clips) : Conversation(clips)
		{
			player.tuning.hideJumps = true;
			player.onGlitch = [this] { ++sounds; };
		}

		int sounds = 0;  // so many crackles have been heard

		int Glitches() const { return player.counts.glitches; }

		// Lets time go by until the picture is clear, but at most so long. Returns how long it took.
		double RunUntilClear(double most)
		{
			double seconds = 0;
			while (player.Glitching() && seconds < most)
			{
				RunFrame();
				seconds += kFrameSeconds;
			}
			return seconds;
		}

		// The line is skipped. Two frames later the plugin has noticed.
		void Skip()
		{
			EndVoice();
			RunFrame();
			RunFrame();
		}
	};

	void WithTimeEnoughHeMoves(const std::wstring& clips)
	{
		ConversationWithGlitches talk(clips);
		talk.player.tuning.jumpSpeed = kNothingIsAJump;
		talk.BeginWithHimWaiting();
		talk.Say(kFirstLine, talk.LeadSeconds(kFirstLine));
		Check(talk.Glitches() == 0 && talk.Shows(kFirstLine),
		      "he's interrupted while he waits, and has time enough: he moves, without a glitch");
		talk.Run(talk.VoiceSeconds(kFirstLine) - 0.05);
		talk.EndVoice();
		talk.Run(0.2);
		talk.Say(kSecondLine, 0.3);
		Check(talk.Glitches() == 0, "the next line of the same speech: no glitch either");
	}

	void SkippedLines(const std::wstring& clips)
	{
		ConversationWithGlitches talk(clips);
		talk.Say(kSecondLine, 0.3);
		talk.Run(1.5);
		talk.Skip();
		const size_t wholePicture = static_cast<size_t>(talk.player.Width()) * talk.player.Height() * kBytesPerPixel;
		Check(talk.player.Glitching() && talk.Glitches() == 1 && talk.sounds == 1 &&
		          talk.player.Pixels().size() == wholePicture,
		      "a line is skipped: the glitch begins at once, with its sound");

		const double lead = talk.LeadSeconds(kThirdLine);
		talk.Say(kThirdLine, lead);
		talk.Run(0.1);
		const bool isThere = talk.Shows(kThirdLine) && talk.InStep() && !talk.player.Changing();
		const double clearAfter = talk.RunUntilClear(2);
		Tell("(the next line's voice came %.0f ms after it was listed; the glitch was over %.2f s after it began"
		     " to be heard)",
		     lead * 1000, clearAfter + 0.1);
		Check(isThere && talk.Glitches() == 1 && clearAfter < 0.4,
		      "the next line comes in behind it, in step with its voice, and the picture is soon clear");

		talk.Run(1);
		talk.EndVoice();
		talk.Run(0.35);
		Check(talk.ShowsRestOf(kThirdLine) && talk.Glitches() == 2 && !talk.player.Changing() &&
		          talk.RunUntilClear(2) < 0.5,
		      "the last line is skipped: he waits, behind a glitch");
		talk.Run(3);
		Check(!talk.player.Glitching() && talk.Glitches() == 2, "and then it's quiet");
	}

	void InterruptedWithoutTime(const std::wstring& clips)
	{
		ConversationWithGlitches talk(clips);
		talk.player.tuning.jumpSpeed = kEverythingIsAJump;
		talk.BeginWithHimWaiting();
		const double lead = talk.LeadSeconds(kFirstLine);
		talk.Announce(kFirstLine);
		double waits = 0;
		talk.Run(lead, [&] { waits += talk.ShowsIdle() ? Conversation::kFrameSeconds : 0; });
		talk.StartVoice();
		talk.Run(0.1);
		Tell("(voice after %.0f ms; until %.2f s after the choice he just went on waiting)", lead * 1000, waits);
		Check(talk.Shows(kFirstLine) && talk.InStep() && talk.Glitches() == 1 && waits > lead - 0.33 && waits > 0.08 &&
		          talk.RunUntilClear(2) < 0.4,
		      "he's interrupted and has no time: he waits until just before the voice, then a glitch, and he speaks");
	}

	// As fast as anybody can.
	void FiveLinesSkippedInASecond(const std::wstring& clips)
	{
		ConversationWithGlitches talk(clips);
		talk.player.tuning.jumpSpeed = kEverythingIsAJump;
		talk.Say(kFirstLine, 0.35);
		talk.Run(0.5);
		for (const char* line : {kSecondLine, kThirdLine, kSecondLine, kThirdLine, kSecondLine})
		{
			talk.Run(0.12);
			talk.EndVoice();
			talk.Say(line, 0.05);
		}
		talk.Run(0.8);
		Check(talk.Shows(kSecondLine) && talk.InStep() && !talk.player.Glitching(),
		      "five lines skipped in a second: the last one plays, and the picture is clear");
	}

	// Seven glitches are two rounds of the three kinds and one more.
	void TheThreeKinds(const std::wstring& clips)
	{
		constexpr int kSkips = 7;
		ConversationWithGlitches talk(clips);
		talk.Say(kSecondLine, 0.35);
		std::vector<int> kinds;
		std::array<int, TornPicture::kKinds> timesSeen{};
		for (int i = 0; i < kSkips; ++i)
		{
			talk.Run(0.7);
			talk.Skip();
			kinds.push_back(talk.player.GlitchKind());
			++timesSeen[kinds.back()];
			talk.Say(i % 2 ? kSecondLine : kThirdLine, 0.3);
		}
		const bool twiceInARow = std::adjacent_find(kinds.begin(), kinds.end()) != kinds.end();
		Check(talk.Glitches() == kSkips && !twiceInARow && *std::min_element(timesSeen.begin(), timesSeen.end()) >= 2,
		      "the three kinds take turns: each once before one comes again");
	}
}

void TestJumps(const std::wstring& clips)
{
	WithTimeEnoughHeMoves(clips);
	SkippedLines(clips);
	InterruptedWithoutTime(clips);
	FiveLinesSkippedInASecond(clips);
	TheThreeKinds(clips);
}

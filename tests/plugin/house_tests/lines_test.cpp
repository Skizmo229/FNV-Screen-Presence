// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Whether Mr. House's videos keep step with his voice. See house_tests.h.
#include "house_tests.h"

#include "conversation.h"
#include "engine/game_data.h"
#include "engine/hash_map.h"
#include "engine/memory.h"
#include "engine/voices.h"
#include "made_up_game/audio.h"
#include "shared/checks.h"

#include <windows.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace
{
	// The two sentences with which he welcomes the player. With the second one begins a movement of his whole face.
	constexpr const char* kFirstSentence = "VDialogueMrHouse_GREETING_00116B50_1";
	constexpr const char* kNextSentence = "VDialogueMrHouse_GREETING_00116B50_2";

	// Between two lines of a speech he may rest for a moment, as people do, but not for longer.
	constexpr double kLongestRestSeconds = 0.5;

	// From when the game lists the next line of a speech until it is heard, if a test has no reason for another time.
	constexpr double kUsualLeadSeconds = 0.35;

	// The list of sounds also has a hum and a voice of Victor's.
	void OtherVoicesAreIgnored(const std::wstring& clips)
	{
		Conversation talk(clips);
		talk.Run(0.5);
		Check(!talk.player.Active(), "other sounds and voices are ignored");
	}

	// The game leaves 0.25 s between two lines.
	void TwoLinesOfASpeech(const std::wstring& clips)
	{
		Conversation talk(clips);
		talk.Announce(kFirstLine);
		talk.Run(0.3);
		Check(talk.Shows(kFirstLine) && talk.player.CurrentStart() < 0,
		      "he gets ready before the voice, without speaking");
		talk.Run(0.3);
		talk.StartVoice();
		talk.Run(1);
		Check(talk.Shows(kFirstLine) && talk.InStep(), "first line starts with its voice");
		talk.Run(talk.VoiceSeconds(kFirstLine) - 1);
		talk.EndVoice();
		talk.Run(0.45);
		Check(talk.Shows(kFirstLine), "he waits for the next voice instead of running ahead");
		talk.Say(kSecondLine, kUsualLeadSeconds);
		talk.Run(0.3);
		Check(talk.Shows(kSecondLine) && talk.InStep(), "second line starts with its voice, late gap included");
	}

	void SkippedLines(const std::wstring& clips)
	{
		Conversation talk(clips);
		talk.Say(kSecondLine, kUsualLeadSeconds);
		talk.Run(2);
		talk.EndVoice();
		talk.Say(kThirdLine, kUsualLeadSeconds);
		talk.Run(0.3);
		Check(talk.Shows(kThirdLine) && talk.InStep(), "skipping a line jumps to the next one");
		talk.Run(1);
		talk.EndVoice();  // and the last one is skipped too
		talk.Run(0.6);
		Check(talk.ShowsRestOf(kThirdLine), "skipping the last line makes him rest right away");
		talk.Run(3);
		Check(talk.ShowsRestOf(kThirdLine), "he waits in that line's own loop");
		talk.Run(17);
		Check(talk.ShowsIdle(), "and goes on with the long idle while you choose (20 s)");
	}

	void AVoiceThatStartsLate(const std::wstring& clips)
	{
		Conversation talk(clips);
		talk.BeginWithHimWaiting();
		talk.Announce(kLineWithShutEyes);
		talk.Run(1);
		talk.StartVoice();
		talk.Run(0.5);
		Check(talk.Shows(kLineWithShutEyes) && talk.InStep(), "a voice that starts late is followed late");
		talk.Run(talk.VoiceSeconds(kLineWithShutEyes) - 0.5);
		talk.EndVoice();
		talk.Run(5);
		Check(talk.ShowsRestOf(kLineWithShutEyes), "after a finished line he rests in his own loop");
	}

	// He moves early into a line whose video starts with a blink, but his eyes don't shut before the voice is about to
	// start: he would look asleep.
	void ALineThatStartsWithShutEyes(const std::wstring& clips)
	{
		Conversation talk(clips);
		talk.BeginWithHimResting(kLineWithShutEyes);
		const double lead = talk.LeadSeconds(kLineWithShutEyes);
		talk.Announce(kLineWithShutEyes);
		talk.Run(lead - 0.25);
		const FaceMorph::Seen onHisWay = talk.player.Seen();
		Check(lead > 0.8 && talk.Shows(kLineWithShutEyes) && onHisWay.eyes == 0 && onHisWay.face > 0.3f,
		      "a line that starts with shut eyes: he's on his way, his face as well, but with his eyes open");
		talk.Run(0.25);
		talk.StartVoice();
		talk.Run(0.1);
		Check(talk.Shows(kLineWithShutEyes) && talk.InStep() && talk.player.Seen().eyes == 1,
		      "they shut just as the voice starts");
	}

	void AVoiceThatStartsEarly(const std::wstring& clips)
	{
		Conversation talk(clips);
		talk.BeginWithHimResting(kLineWithShutEyes);
		talk.Say(kLineWithShutEyes, 0.13);  // instead of a second
		talk.Run(0.03);
		const float seenAtFirst = talk.player.Seen().face;
		talk.Run(0.32);
		Check(talk.Shows(kLineWithShutEyes) && talk.InStep() && seenAtFirst < 0.3f && talk.player.Seen().eyes == 1,
		      "the voice comes much sooner than expected: he hurries, without a jump");
	}

	// Whether a picture differs from the one before by more than what the compression of a video does.
	bool HasMoved(const PixelBuffer& before, const PixelBuffer& after)
	{
		constexpr size_t kStep = 101;          // it is enough to look at some of the bytes
		constexpr size_t kBytesPerChange = 50;  // one step of brightness for so many of those bytes is enough
		size_t difference = 0;
		for (size_t i = 0; i < before.size(); i += kStep)
			difference += std::abs(before[i] - after[i]);
		return difference > before.size() / kStep / kBytesPerChange;
	}

	// Lets so much time go by. Returns how much the picture has changed from its beginning to its end, 0 to 255.
	double ChangeWithin(Conversation& talk, double seconds)
	{
		constexpr size_t kStep = 101;  // it is enough to look at some of the bytes
		const PixelBuffer before = talk.player.Pixels();
		talk.Run(seconds);
		const PixelBuffer& after = talk.player.Pixels();
		double difference = 0;
		for (size_t i = 0; i < before.size(); i += kStep)
			difference += std::abs(before[i] - after[i]);
		return difference * kStep / before.size();
	}

	// The clip is at full speed from its first picture on. If he came to a stop just before it, it would look as if
	// somebody had pulled him.
	void ALineThatStartsWithANod(const std::wstring& clips)
	{
		constexpr double kMoment = 0.1;
		constexpr double kLeastPart = 0.3;  // of what happens just after the voice has started
		Conversation talk(clips);
		talk.BeginWithHimWaiting();
		talk.Announce(kLineWithANod);
		talk.Run(talk.LeadSeconds(kLineWithANod) - kMoment);
		const double before = ChangeWithin(talk, kMoment);
		talk.StartVoice();
		const double after = ChangeWithin(talk, kMoment);
		Tell("(in the tenth of a second before the voice the picture changes by %.1f, in the one after it by %.1f)", before,
		     after);
		Check(talk.Shows(kLineWithANod) && talk.InStep() && before > kLeastPart * after,
		      "a line that starts with a nod: he's nodding before the voice starts");
		talk.Run(0.4);
		Check(talk.InStep() && talk.player.Seen().face == 1 && !talk.player.Changing(), "and goes on with the clip");
	}

	// Lets so much time go by. Returns for how long the picture stood still in it, at the longest.
	double LongestStandstill(Conversation& talk, double seconds)
	{
		double longest = 0;
		double still = 0;
		PixelBuffer before = talk.player.Pixels();
		talk.Run(seconds, [&] {
			still = HasMoved(before, talk.player.Pixels()) ? 0 : still + Conversation::kFrameSeconds;
			longest = std::max(longest, still);
			before = talk.player.Pixels();
		});
		return longest;
	}

	// A whole speech with the pauses that the game really makes: he doesn't stand still for long between two lines.
	void ASpeechWithTheGamesPauses(const std::wstring& clips)
	{
		constexpr const char* kSpeech[] = {
			"VDialogueM_VDialogueMrHous_00118A09_3",
			"VDialogueM_VDialogueMrHous_00118A09_2",
			"VDialogueM_VDialogueMrHous_00118A09_1",
		};
		Conversation talk(clips);
		talk.BeginWithHimResting(kLineWithShutEyes);
		double stoodStill = 0;
		double outOfStep = 0;
		for (const char* line : kSpeech)
		{
			talk.Announce(line);
			stoodStill = std::max(stoodStill, LongestStandstill(talk, talk.LeadSeconds(line)));
			talk.StartVoice();
			talk.Run(0.1);
			outOfStep = std::max(outOfStep, talk.MsOutOfStep());
			Check(talk.Shows(line) && !talk.player.Changing(),
			      "a line of a speech: he's all there a tenth of a second after the voice has started");
			talk.Run(talk.VoiceSeconds(line) - 0.1);
			talk.EndVoice();
			talk.Run(0.03);
		}
		Tell("(he stands still for at most %.2f s; the lines are at most %.0f ms off)", stoodStill, outOfStep);
		Check(stoodStill < kLongestRestSeconds && outOfStep < Conversation::kMostMsOutOfStep,
		      "with the game's pauses he rests only for a moment between the lines, and each starts with its voice");
	}

	// Between two sentences he comes to rest for a moment, and has begun to move when the next voice starts.
	void TheNextSentenceComesSmoothly(const std::wstring& clips)
	{
		constexpr double kMoment = 0.1;
		constexpr double kLeastPart = 0.15;  // of what happens just after the voice has started
		Conversation talk(clips);
		talk.Say(kFirstSentence, talk.LeadSeconds(kFirstSentence));
		talk.Run(talk.VoiceSeconds(kFirstSentence));
		talk.EndVoice();
		double stoodStill = LongestStandstill(talk, 0.43);
		talk.Announce(kNextSentence);
		stoodStill = std::max(stoodStill, LongestStandstill(talk, talk.LeadSeconds(kNextSentence) - kMoment));
		const bool isStillThere = talk.Shows(kFirstSentence);
		const double before = ChangeWithin(talk, kMoment);
		talk.StartVoice();
		const double after = ChangeWithin(talk, kMoment);
		Tell("(he stands still for at most %.2f s; the picture changes by %.1f before the voice and by %.1f after it)",
		     stoodStill, before, after);
		Check(isStillThere && stoodStill < kLongestRestSeconds && before > kLeastPart * after,
		      "between two sentences he rests only for a moment, and moves before the voice starts");
		Check(talk.Shows(kNextSentence) && talk.InStep() && talk.Glitches() == 0, "and the next one starts with its voice");
	}

	// The first line in _order.txt that has no clip: some of his lines are never seen on this screen.
	std::string FindLineWithoutVideo(const std::wstring& clips)
	{
		ClipLibrary library;
		library.Read(clips);
		std::ifstream order((clips + L"\\_order.txt").c_str());
		for (std::string word; order >> word;)
		{
			const std::string line = word.substr(0, word.find(':'));
			if (!library.Has(std::wstring(line.begin(), line.end())))
				return line;
		}
		return "VDialogueM_VDialogueMrHous_00000000_1";
	}

	void ALineWithoutAVideo(const std::wstring& clips)
	{
		Conversation talk(clips);
		talk.BeginWithHimResting(kSecondLine);
		talk.Say(FindLineWithoutVideo(clips), 0.3);
		talk.Run(3);
		Check(talk.ShowsAnyRest() || talk.ShowsIdle(), "a line without a video: he keeps resting");
		talk.EndVoice();
		talk.Say(kLineWithShutEyes, 0.3);
		talk.Run(3);
		Check(talk.Shows(kLineWithShutEyes), "the next line with a video plays again");
	}

	// What he looks like in some frames in a row, from now on.
	std::vector<PixelBuffer> RunAndKeep(Conversation& talk, int frames)
	{
		std::vector<PixelBuffer> pictures;
		talk.Run(frames * Conversation::kFrameSeconds, [&] { pictures.push_back(talk.player.Pixels()); });
		return pictures;
	}

	// The same line twice, the second time with a pause in it: afterwards the picture has to be the same as without.
	void ThePausedGame(const std::wstring& clips)
	{
		Conversation talk(clips);
		talk.Say(kLineWithShutEyes, kUsualLeadSeconds);
		talk.Run(1.5);
		const std::vector<PixelBuffer> withoutPause = RunAndKeep(talk, 9);
		talk.EndVoice();
		talk.Run(3);

		talk.Say(kLineWithShutEyes, kUsualLeadSeconds);
		talk.Run(0.7);
		talk.PauseVoice();
		talk.Run(0.05);
		const PixelBuffer paused = talk.player.Pixels();
		talk.Run(5);
		Check(paused == talk.player.Pixels(), "the game is paused in the middle of a line: the picture stands still");
		talk.ResumeVoice();
		talk.Run(0.88);  // 1.58 s of the line in all, which is the middle of those nine pictures
		const auto isShown = [&](const PixelBuffer& picture) { return picture == talk.player.Pixels(); };
		const bool sameAsWithout = std::any_of(withoutPause.begin() + 3, withoutPause.begin() + 6, isShown);
		Check(sameAsWithout && withoutPause.front() != withoutPause.back(),
		      "after the pause he is just where he'd be without it");
	}

	void PausedBeforeTheVoice(const std::wstring& clips)
	{
		Conversation talk(clips);
		talk.BeginWithHimResting(kLineWithShutEyes);
		talk.Announce(kLineWithShutEyes);
		talk.gamePaused = true;
		talk.Run(8);
		const bool waits = !talk.Shows(kLineWithShutEyes) || talk.player.CurrentStart() < 0;
		talk.gamePaused = false;
		talk.Run(0.2);
		talk.StartVoice();
		talk.Run(0.3);
		Check(waits && talk.Shows(kLineWithShutEyes) && talk.InStep(),
		      "paused before the voice starts: he waits, and starts with it");
	}

	// The setting PlayKey: a speech is played without the game, which then has no voices of his.
	void ASpeechThatIsPlayedByKey(const std::wstring& clips)
	{
		Conversation talk(clips);
		talk.menuOpen = false;
		std::vector<std::wstring> begun;
		talk.player.onLine = [&](const std::wstring& clip) { begun.push_back(clip); };
		talk.player.Play(ClipOf(kFirstLine));
		const double voices =
			talk.VoiceSeconds(kFirstLine) + talk.VoiceSeconds(kSecondLine) + talk.VoiceSeconds(kThirdLine);
		talk.Run(voices + 4);  // each video goes on for a while after its voice
		const std::vector<std::wstring> speech = {ClipOf(kFirstLine), ClipOf(kSecondLine), ClipOf(kThirdLine)};
		Check(begun == speech && talk.ShowsRestOf(kThirdLine),
		      "a speech that is played by key: one line after the other, and then he rests");
	}

	// He also talks in places where his screen isn't.
	void WithoutHisScreen(const std::wstring& clips)
	{
		Conversation talk(clips);
		talk.screenWorks = false;
		talk.Say(kLineWithShutEyes, 0.3);
		talk.Run(1);
		Check(!talk.player.Active(), "nothing happens where House's screen isn't loaded");
		talk.EndVoice();

		talk.screenWorks = true;
		talk.Say(FindLineWithoutVideo(clips), 0.3);
		talk.Run(1);
		Check(talk.ShowsIdle(), "a line without a video at first: he comes alive and waits");
		talk.EndVoice();

		talk.menuOpen = false;
		talk.Run(17);
		talk.player.Stop();
		talk.Run(2);
		talk.screenWorks = false;
		talk.Say(kLineWithShutEyes, 0.3);
		Check(!talk.player.Active(), "and still nothing without the screen");
	}

	// How many voices of his the plugin finds, or -1. Another thread asks, because a thread that holds a lock may take
	// it again.
	int CountVoices()
	{
		int count = 0;
		std::thread([&] {
			engine::Voice list[8];
			count = engine::VoiceReader(engine::kVoices_House).Read(list, 8);
		}).join();
		return count;
	}

	// Another thread of the game changes the list of sounds, and it can be broken.
	void TheListOfSounds()
	{
		made_up_game::AudioManager audio;
		audio.Start(made_up_game::VoicePath("CreatureUniqueMrHouse", kFirstLine), made_up_game::VoiceState::kListed);
		const auto audioManager = reinterpret_cast<void*>(engine::kAddr_AudioManager);
		CRITICAL_SECTION& lock = engine::At<CRITICAL_SECTION>(audioManager, engine::kAudio_Locks[2]);
		EnterCriticalSection(&lock);
		Check(CountVoices() == -1, "a busy audio list is skipped, not waited for");
		LeaveCriticalSection(&lock);
		Check(CountVoices() == 1, "and every lock is released again");

		const auto nowhere = reinterpret_cast<engine::MapEntry**>(0x10);
		engine::At<engine::MapEntry**>(audioManager, engine::kAudio_PlayingSounds + engine::kMap_Buckets) = nowhere;
		Check(CountVoices() == -1, "a broken audio list doesn't crash");
	}
}

void TestLines(const std::wstring& clips)
{
	OtherVoicesAreIgnored(clips);
	TwoLinesOfASpeech(clips);
	SkippedLines(clips);
	AVoiceThatStartsLate(clips);
	ALineThatStartsWithShutEyes(clips);
	ALineThatStartsWithANod(clips);
	AVoiceThatStartsEarly(clips);
	TheNextSentenceComesSmoothly(clips);
	ASpeechWithTheGamesPauses(clips);
	ALineWithoutAVideo(clips);
	ThePausedGame(clips);
	PausedBeforeTheVoice(clips);
	ASpeechThatIsPlayedByKey(clips);
	WithoutHisScreen(clips);
	TheListOfSounds();
}

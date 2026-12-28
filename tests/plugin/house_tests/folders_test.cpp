// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Folders of clips that lack something, or in which not all is alike. See house_tests.h.
#include "house_tests.h"

#include "conversation.h"
#include "shared/checks.h"
#include "util/log.h"

#include <windows.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <iterator>
#include <string>
#include <thread>
#include <utility>

namespace
{
	// A folder of clips in the test's own folder, with copies of some of his. It begins with his idle and the still
	// picture.
	class OwnFolder
	{
	public:
		OwnFolder(const std::string& name, const std::wstring& clips) : from_(clips), path_(name)
		{
			std::filesystem::remove_all(path_);
			std::filesystem::create_directories(path_);
			Copy(from_ / "_idle.mp4", "_idle.mp4");
			Copy(from_ / "_portrait.bmp", "_portrait.bmp");
		}

		// The clip of a line.
		void Add(const std::string& line) { Copy(from_ / (ClipOf(line) + L".mp4"), ClipOf(line) + L".mp4"); }

		// Any other clip, as the one of this line.
		void AddAs(const std::string& line, const std::filesystem::path& clip) { Copy(clip, ClipOf(line) + L".mp4"); }

		// One of the lists (video/clip_library.h).
		void Write(const std::string& name, const std::string& text) const { std::ofstream(path_ / name) << text; }

		std::wstring Path() const { return path_.wstring(); }

	private:
		void Copy(const std::filesystem::path& from, const std::filesystem::path& name)
		{
			std::filesystem::copy_file(from, path_ / name);
		}

		std::filesystem::path from_;
		std::filesystem::path path_;
	};

	// Whether something is done within some seconds. If it isn't, nothing can end it any more, and so the program ends.
	void CheckThatItEnds(const std::function<void()>& action, const char* what)
	{
		constexpr auto kLongest = std::chrono::seconds(30);
		std::packaged_task<void()> task(action);
		std::future<void> result = task.get_future();
		std::thread thread(std::move(task));
		const bool hasEnded = result.wait_for(kLongest) == std::future_status::ready;
		Check(hasEnded, what);
		if (!hasEnded)
			std::_Exit(FinishChecks());
		thread.join();
		result.get();
	}

	// The clips of his robot at Hoover Dam have no _order.txt: then the numbers in the names say what comes next, and
	// they have no end.
	void WithoutAnOrder(const std::wstring& clips)
	{
		OwnFolder folder("clips_without_order", clips);
		folder.Add(kFirstLine);
		Conversation talk(folder.Path());
		const auto skipLine = [&] {
			talk.Announce(kFirstLine);
			talk.Run(0.3);
			talk.EndVoice();  // before it could be heard
			talk.Run(1);
		};
		CheckThatItEnds(skipLine, "clips without an order: a line is cut off, and the game doesn't stand still");
		Check(talk.ShowsIdle(), "and he waits in his idle");
	}

	// A line at Hoover Dam: how long its voice is, and how long it took in the game until it was heard.
	struct DamLine
	{
		const char* name;
		double voiceSeconds;
		double leadSeconds;
	};

	// He says all of them himself, one after the other, as in the game.
	constexpr DamLine kSpeechAtTheDam[] = {
		{"VFreeformH_VFreeformHoover_0015A0BB_1", 7.79, 0.17}, {"VFreeformH_VFreeformHoover_00159B36_1", 10.01, 0.18},
		{"VFreeformH_VFreeformHoover_00159B37_1", 7.37, 0.26}, {"VFreeformH_VFreeformHoover_00159B37_2", 6.82, 0.57},
		{"VFreeformH_VFreeformHoover_00159B38_1", 10.28, 0.27}, {"VFreeformH_VFreeformHoover_00159B38_2", 8.31, 0.24},
		{"VFreeformH_VFreeformHoover_00159B3A_1", 9.51, 0.23}, {"VFreeformH_VFreeformHoover_00159B3C_1", 9.03, 0.19},
		{"VFreeformH_VFreeformHoover_00159B3D_1", 5.55, 0.17},
	};

	// No list says how long those voices are, and each video goes on for a moment after its voice. That a line is over
	// is not to be taken for a line that was cut off.
	void WithoutLengths(const std::wstring& damClips)
	{
		constexpr double kUntilTheNextLine = 0.05;
		Conversation talk(damClips);
		talk.player.tuning.hideJumps = true;
		talk.BeginWithHimWaiting();
		int linesInStep = 0;
		int glitchesBefore = 0;
		for (const DamLine& line : kSpeechAtTheDam)
		{
			talk.Say(line.name, line.leadSeconds);
			if (!glitchesBefore)
				glitchesBefore = talk.Glitches();  // into the first line he may jump: he was waiting
			talk.Run(line.voiceSeconds - 1);
			linesInStep += talk.Shows(line.name) && talk.InStep();
			talk.Run(1);
			talk.EndVoice();
			talk.Run(kUntilTheNextLine);
		}
		Tell("(%d glitches between nine lines)", talk.Glitches() - glitchesBefore);
		Check(linesInStep == static_cast<int>(std::size(kSpeechAtTheDam)) && talk.Glitches() == glitchesBefore,
		      "Hoover Dam: he says one line after the other, in step with his voice, and without a glitch");
	}

	// One that really is cut off is still seen as such.
	void SkippedWithoutLengths(const std::wstring& damClips)
	{
		const DamLine& first = kSpeechAtTheDam[1];
		const DamLine& second = kSpeechAtTheDam[2];
		Conversation talk(damClips);
		talk.player.tuning.hideJumps = true;
		talk.Say(first.name, first.leadSeconds);
		talk.Run(3);
		talk.EndVoice();
		talk.Run(0.05);
		const bool isHidden = talk.Glitches() == 1 && talk.player.Glitching();
		talk.Say(second.name, second.leadSeconds);
		talk.Run(1);
		Check(isHidden && talk.Glitches() == 1 && talk.Shows(second.name) && talk.InStep(),
		      "Hoover Dam: a line is skipped, and a glitch hides the jump into the next one");

		talk.Run(second.voiceSeconds - 3);
		talk.EndVoice();
		talk.Run(1);
		Check(talk.Glitches() == 2 && talk.ShowsIdle() && !talk.player.Glitching(),
		      "Hoover Dam: the last line is skipped, and he waits instead of speaking on without a voice");
	}

	// Lets time go by. Returns whether the picture was always as large as the player says, or there was none.
	bool IsWholeWhile(Conversation& talk, double seconds)
	{
		bool isWhole = true;
		talk.Run(seconds, [&] {
			const ClipPlayer& player = talk.player;
			const size_t bytes = static_cast<size_t>(player.Width()) * player.Height() * kBytesPerPixel;
			isWhole = isWhole && (player.Pixels().size() == bytes || !player.Active());
		});
		return isWhole;
	}

	// He says a line, which is then cut off. Whether he was seen saying it, and the picture was whole all the time.
	bool SaysAndIsCutOff(Conversation& talk, const std::string& line, double leadSeconds)
	{
		talk.Announce(line);
		bool isWhole = IsWholeWhile(talk, leadSeconds);
		talk.StartVoice();
		isWhole = IsWholeWhile(talk, 1) && isWhole;
		const bool isSeen = talk.Shows(line) && talk.InStep();
		talk.EndVoice();
		return isSeen && isWhole;
	}

	// There is no way from a picture into one of another size: he is there at once. guarded_memory.cpp ends the program
	// if anything is read beyond the end of the smaller one.
	void ClipsOfTwoSizes(const std::wstring& clips, const std::wstring& smallerClips, bool withGlitches)
	{
		constexpr const char* kSmallLine = "VDialogueSmall_VDialogueSmall_00000001_1";
		// With this one the cut comes between two drawings of the glitch, when the last one still has the other size.
		constexpr double kLeadSeconds = 0.455;
		OwnFolder folder(withGlitches ? "clips_of_two_sizes_glitches" : "clips_of_two_sizes", clips);
		folder.Add(kFirstLine);
		folder.AddAs(kSmallLine, std::filesystem::path(smallerClips) / "_idle.mp4");
		const std::string largeClip = Narrow(ClipOf(kFirstLine));
		const std::string smallClip = Narrow(ClipOf(kSmallLine));
		folder.Write("_order.txt", largeClip + ":3.58\n" + smallClip + ":3.5\n");
		folder.Write("_lead.txt", largeClip + " 455\n" + smallClip + " 455\n");

		Conversation talk(folder.Path());
		talk.player.tuning.hideJumps = withGlitches;
		talk.BeginWithHimWaiting();
		const UINT largeWidth = talk.player.Width();
		const bool intoSmall = SaysAndIsCutOff(talk, kSmallLine, kLeadSeconds);
		const UINT smallWidth = talk.player.Width();
		const bool intoLarge = SaysAndIsCutOff(talk, kFirstLine, kLeadSeconds);
		const bool intoSmallAtOnce = SaysAndIsCutOff(talk, kSmallLine, 0.05);
		const bool intoIdle = IsWholeWhile(talk, 3) && talk.ShowsIdle();
		Check(smallWidth && smallWidth < largeWidth && intoSmall && intoLarge && intoSmallAtOnce && intoIdle,
		      withGlitches ? "clips of two sizes, with glitches: the picture is always whole, and he goes on" :
		                     "clips of two sizes: the picture is always whole, and he goes on");

		const bool intoSmallAgain = SaysAndIsCutOff(talk, kSmallLine, kLeadSeconds);
		talk.follower.Reset();  // it would let him rest
		talk.menuOpen = false;
		talk.player.Stop();
		talk.RunFrame();  // he doesn't move there, because the still picture is a large one
		Check(intoSmallAgain && !talk.player.Active(), "and from the smaller one back to the still picture at once");
	}
}

void TestFolders(const std::wstring& clips, const std::wstring& smallerClips)
{
	WithoutAnOrder(clips);
	WithoutLengths(smallerClips);
	SkippedWithoutLengths(smallerClips);
	ClipsOfTwoSizes(clips, smallerClips, false);
	ClipsOfTwoSizes(clips, smallerClips, true);
}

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
	ClipsOfTwoSizes(clips, smallerClips, false);
	ClipsOfTwoSizes(clips, smallerClips, true);
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See packed_mod_test.h. No made-up game is needed here, and the computer's own time counts.
#include "packed_mod_test.h"

#include "settings/config.h"
#include "shared/checks.h"
#include "util/clock.h"
#include "util/paths.h"
#include "video/clip_player.h"
#include "video/playback.h"

#include <windows.h>

#include <string>

namespace
{
	// So many videos belong into the folders that these settings name.
	struct VideoFolder
	{
		const wchar_t* setting;
		int videos;
	};
	constexpr VideoFolder kVideoFolders[] = {
		{L"ClipDir", 595},           {L"DamClipDir", 16},        {L"DamScreensClipDir", 7},
		{L"ElijahFountainClipDir", 0}, {L"ElijahVaultClipDir", 0},
	};

	constexpr const wchar_t* kDrawings[] = {
		L"Victor", L"Jane", L"Marilyn", L"Police", L"Army", L"YesMan", L"Muggy", L"Berserk", L"Null", L"Cameras",
	};

	constexpr const wchar_t* kSomeLine = L"vdialoguem_vdialoguemrhous_00118a09_3";
	constexpr UINT kVideoWidth = 1728;
	constexpr UINT kVideoHeight = 1080;

	int CountFiles(const std::wstring& pattern)
	{
		WIN32_FIND_DATAW found;
		const HANDLE search = FindFirstFileW(pattern.c_str(), &found);
		if (search == INVALID_HANDLE_VALUE)
			return 0;
		int count = 1;
		while (FindNextFileW(search, &found))
			++count;
		FindClose(search);
		return count;
	}

	// The game's Data folder, as far as this program knows: two above its own.
	std::wstring DataFolder()
	{
		const std::wstring plugins = FolderOf(nullptr);
		const std::wstring nvse = plugins.substr(0, plugins.find_last_of(L'\\'));
		return nvse.substr(0, nvse.find_last_of(L'\\'));
	}

	bool IsInside(const std::wstring& folder, const std::wstring& outer)
	{
		return folder.size() > outer.size() && !_wcsnicmp(folder.c_str(), outer.c_str(), outer.size());
	}

	void CheckVideoFolders(bool hasVideos)
	{
		const std::wstring data = DataFolder();
		for (const VideoFolder& expected : kVideoFolders)
		{
			const std::wstring folder = FolderFromSettings(expected.setting);
			const int count = CountFiles(folder + L"\\*.mp4");
			Tell("%-22ls %ls: %d", expected.setting, folder.c_str(), count);
			Check(IsInside(folder, data) && count == (hasVideos ? expected.videos : 0),
			      "that folder is the mod's own, with all of its videos");
		}
	}

	// Plays a video for three seconds. From its first picture on: right after 3 GB have been unpacked, it may take a
	// moment until the file is open.
	void PlayLine(ClipPlayer& player)
	{
		constexpr double kSeconds = 3;
		constexpr double kMostSecondsToOpen = 5;
		StartMediaFoundation();
		player.Play(kSomeLine);
		const double began = NowSeconds();
		double firstAt = 0;
		int pictures = 0;
		while (firstAt ? NowSeconds() - firstAt < kSeconds : NowSeconds() - began < kMostSecondsToOpen)
		{
			const bool isNew = player.Tick(Now());
			if (isNew && !firstAt)
				firstAt = NowSeconds();
			pictures += isNew;
			Sleep(5);
		}
		Tell("%ux%u, open after %.2f s, then %d pictures in 3 seconds", player.Width(), player.Height(),
		     (firstAt ? firstAt : NowSeconds()) - began, pictures);
		Check(firstAt && player.Width() == kVideoWidth && player.Height() == kVideoHeight && pictures > 60 &&
		          !player.TakeFailure(),
		      "and one of them plays");
	}
}

void TestPackedMod(bool hasVideos)
{
	LoadConfig();
	Check(g_config.playKey == 0 && g_config.stopKey == 0 && g_config.audioFolder.empty(),
	      "the keys and sounds for testing are off");
	CheckVideoFolders(hasVideos);
	for (const wchar_t* drawing : kDrawings)
		Check(CountFiles(FolderOf(nullptr) + L"\\ScreenPresence_" + drawing + L".dat") == 1,
		      "a face's drawings are there");
	ClipPlayer& player = *new ClipPlayer;  // never destroyed: that would wait for its threads
	player.SetFolder(g_config.clipFolder);
	Check(player.Library().Has(kSomeLine) == hasVideos,
	      hasVideos ? "he has his lines" : "without the videos he has no lines, and nothing goes wrong");
	if (hasVideos)
		PlayLine(player);
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Tool: films what the plugin's player (video/clip_player.h) shows on Mr. House's screen, without the game, for people
// to look at. Needs ffmpeg on the path.
//
//     film_player.exe ending <clip folder> <film.mp4> <clip> [<seconds>]
//         His face around the end of this line, from close up: how he comes to rest. With seconds, the line is cut off
//         after that long.
//
//     film_player.exe conversation <clip folder> <film.mp4> <what> ...
//         A conversation in which he can be interrupted, one thing after the other:
//             idle:<seconds>            he waits
//             say:<clip>                he says this line to its end, and rests
//             say:<clip>:<seconds>      he says so much of it; what comes next interrupts him
//             rest                      the line before was skipped, and nothing follows
//
//     film_player.exe session <clip folder> <film.mp4> <ScreenPresence.log> [<first line> [<how many lines>]]
//         What his screen showed in a real session, from the voices in its log. Lines are counted from 0.
//
// "conversation" and "session" also write a table beside the film that says at which second something happens.
//
// Any of them takes settings, to compare how it looks with others: <name>=<number>, with a name from kSettings below
// (video/player_tuning.h says what they are). seed=<number> makes the kinds of glitches come in the same order each
// time. For example, how a line ends if he takes half as long to come to rest:
//
//     film_player.exe ending <clip folder> quicker.mp4 vdialoguem_vdialoguemrhous_00116b4f_2 calmMoreMs=2250
#include "scenes.h"
#include "util/log.h"
#include "util/random.h"
#include "video/playback.h"

#include <windows.h>

#include <cstdio>
#include <cwchar>
#include <iterator>

namespace
{
	struct Setting
	{
		const wchar_t* name;
		int PlayerTuning::*whole = nullptr;
		double PlayerTuning::*fraction = nullptr;
		bool PlayerTuning::*isOn = nullptr;
	};

	constexpr Setting kSettings[] = {
		{L"lineBlendMs", &PlayerTuning::lineBlendMs},
		{L"speechBlendMs", &PlayerTuning::speechBlendMs},
		{L"leadMs", &PlayerTuning::leadMs},
		{L"arrivalMs", &PlayerTuning::arrivalMs},
		{L"holdMs", &PlayerTuning::holdMs},
		{L"restMs", &PlayerTuning::restMs},
		{L"restBlendMs", &PlayerTuning::restBlendMs},
		{L"calmMoreMs", &PlayerTuning::calmMoreMs},
		{L"cutOffMs", &PlayerTuning::cutOffMs},
		{L"glitchRiseMs", &PlayerTuning::glitchRiseMs},
		{L"glitchFallMs", &PlayerTuning::glitchFallMs},
		{L"cutLeadMs", &PlayerTuning::cutLeadMs},
		{L"calmFromPixels", nullptr, &PlayerTuning::calmFromPixels},
		{L"calmReachPixels", nullptr, &PlayerTuning::calmReachPixels},
		{L"calmHesitation", nullptr, &PlayerTuning::calmHesitation},
		{L"calmEvenShare", nullptr, &PlayerTuning::calmEvenShare},
		{L"jumpSpeed", nullptr, &PlayerTuning::jumpSpeed},
		{L"slowRest", nullptr, nullptr, &PlayerTuning::slowRest},
		{L"hideJumps", nullptr, nullptr, &PlayerTuning::hideJumps},
	};

	// Takes over <name>=<number>. False if there is no such setting.
	bool ReadSetting(const std::wstring& argument, PlayerTuning& tuning)
	{
		const size_t equals = argument.find(L'=');
		const std::wstring name = argument.substr(0, equals);
		const double number = _wtof(argument.c_str() + equals + 1);
		if (name == L"seed")
		{
			RandomSource().seed(static_cast<unsigned>(number));
			return true;
		}
		for (const Setting& setting : kSettings)
		{
			if (name != setting.name)
				continue;
			if (setting.whole)
				tuning.*setting.whole = static_cast<int>(number);
			else if (setting.fraction)
				tuning.*setting.fraction = number;
			else
				tuning.*setting.isOn = number != 0;
			return true;
		}
		return false;
	}

	struct Scene
	{
		const wchar_t* name;
		int (*film)(ClipPlayer& player, const std::wstring& film, const std::vector<std::wstring>& arguments);
	};

	constexpr Scene kScenes[] = {
		{L"ending", FilmEnding},
		{L"conversation", FilmConversation},
		{L"session", FilmSession},
	};

	const Scene* FindScene(const wchar_t* name)
	{
		for (const Scene& scene : kScenes)
			if (!wcscmp(scene.name, name))
				return &scene;
		return nullptr;
	}
}

void TickWhenReady(ClipPlayer& player, MediaTime now)
{
	while (!player.Ready())
		Sleep(1);
	player.Tick(now);
}

int wmain(int argc, wchar_t** argv)
{
	const Scene* const scene = argc > 4 ? FindScene(argv[1]) : nullptr;
	if (!scene)
	{
		printf("usage: film_player.exe ending|conversation|session <clip folder> <film.mp4> ...\n"
		       "The top of tools/film_player/film_player.cpp says what each of them films.\n");
		return 2;
	}
	g_logFile = stdout;
	StartMediaFoundation();
	ClipPlayer player;
	player.SetFolder(argv[2]);
	std::vector<std::wstring> arguments;
	for (int i = 4; i < argc; ++i)
	{
		if (!wcschr(argv[i], L'='))
			arguments.push_back(argv[i]);
		else if (!ReadSetting(argv[i], player.tuning))
		{
			printf("there is no setting like %s\n", Narrow(argv[i]).c_str());
			return 2;
		}
	}
	const int code = arguments.empty() ? 2 : scene->film(player, argv[3], arguments);
	player.Reset();
	return code;
}

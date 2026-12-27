// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Tests of Mr. House's videos: a made-up conversation with him, and what his screen shows.
//
//     house_tests.exe lines|jumps|waits <folder of his clips>
//     house_tests.exe folders <folder of his clips> <folder of his clips at Hoover Dam>
//
// house_tests/house_tests.h says what each of them is about. They need the clips of the workspace.
#include "house_tests/house_tests.h"

#include "shared/checks.h"
#include "util/log.h"
#include "video/playback.h"

#include <cstdio>
#include <exception>
#include <string>

namespace
{
	// False if there is no such test, or it needs other arguments.
	bool RunTest(const std::wstring& name, int folders, wchar_t** folder)
	{
		if (name == L"lines" && folders == 1)
			TestLines(folder[0]);
		else if (name == L"jumps" && folders == 1)
			TestJumps(folder[0]);
		else if (name == L"waits" && folders == 1)
			TestWaits(folder[0]);
		else if (name == L"folders" && folders == 2)
			TestFolders(folder[0], folder[1]);
		else
			return false;
		return true;
	}
}

int wmain(int argc, wchar_t** argv)
{
	OpenLog(L"plugin.log");
	StartMediaFoundation();
	try
	{
		if (argc > 2 && RunTest(argv[1], argc - 2, argv + 2))
			return FinishChecks();
	}
	catch (const std::exception& problem)  // a file can't be copied, for example
	{
		Check(false, problem.what());
		return FinishChecks();
	}
	printf("usage: house_tests.exe lines|jumps|waits <folder of his clips>\n"
	       "       house_tests.exe folders <folder of his clips> <folder of his clips at Hoover Dam>\n");
	return 2;
}

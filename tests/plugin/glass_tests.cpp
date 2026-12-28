// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Tests of the curved glass over the screens (src/glass): how it looks, what it leaves alone, how it is seen from the
// sides, and whether there is time for it.
//
//     glass_tests.exe <file of a robot's face> <one of Mr. House's clips>
//
// The pictures that are judged are saved as .png in the folder in which the program runs, for people to look at.
#include "glass_tests/glass_tests.h"

#include "shared/checks.h"
#include "util/log.h"

#include <cstdio>
#include <exception>

int wmain(int argc, wchar_t** argv)
{
	if (argc != 3)
	{
		printf("usage: glass_tests.exe <file of a robot's face> <one of Mr. House's clips>\n");
		return 2;
	}
	OpenLog(L"plugin.log");
	try
	{
		TestRobotScreen(argv[1]);
		TestPlainPictures();
		TestScanLines();
		TestVideos(argv[2]);
	}
	catch (const std::exception& problem)
	{
		Check(false, problem.what());
	}
	return FinishChecks();
}

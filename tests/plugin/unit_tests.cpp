// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Tests of small parts of the plugin that can be tried one by one. They take about a second and need neither the game
// nor a workspace, so they also run on GitHub (.github/workflows/build.yml).
//
//     unit_tests.exe
#include "unit_tests/unit_tests.h"

#include "shared/checks.h"
#include "util/random.h"

int main()
{
	RandomSource().seed(1);  // the same random numbers every time
	TestShuffleBag();
	TestConfig();
	TestClipLibrary();
	TestSentencePause();
	TestHeadMovement();
	TestPictureView();
	TestCracks();
	TestScreenColoursOfGreys();
	return FinishChecks();
}

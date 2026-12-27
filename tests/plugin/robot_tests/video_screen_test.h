// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Videos on another screen than Mr. House's big one: they turn up when there is one for a line, wait after it, and
// leave the game's picture alone otherwise. Such a video can also take only the right half of the game's picture.
#pragma once

#include <string>

struct VideosForTest
{
	std::wstring folder;
	std::wstring line;       // one of them: a voice file
	double lineSeconds = 0;
	bool isRightHalf = false;
};

void TestVideoScreen(const VideosForTest& videos);

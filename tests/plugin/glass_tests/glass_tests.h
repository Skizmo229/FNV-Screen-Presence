// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The tests of the curved glass, by what is behind it.
#pragma once

#include <functional>
#include <string>

// The face of a robot that holds still, with and without the glass, and seen from the sides.
void TestRobotScreen(const std::wstring& faceFile);

// Pictures that are made up so that only the glass can be seen, or how a picture rolls behind it; and how the view
// follows the player.
void TestPlainPictures();

// The scan lines on such pictures.
void TestScanLines();

// A picture of a video, on the thread that draws the glass in the game.
void TestVideos(const std::wstring& clip);

// How many milliseconds something takes at best. The computer may be busy with something else for a moment: if it takes
// longer than the limit, it gets another chance a little later, several times.
double BestMilliseconds(double limit, const std::function<void()>& action);

// How strongly the glass is drawn, unless a test needs something else: percent.
constexpr int kUsualStrength = 100;

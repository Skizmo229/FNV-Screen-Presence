// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The screens in Hoover Dam's power plant, at the end of the story: on the control panel and on the walls either Mr.
// House turns up, as a video, or Yes Man, who is drawn live. Mr. House's robot at the dam has the same picture in the
// game as those screens: both may not fight over it. What the control panel shows is in dam.mp4.
#pragma once

#include <string>

// yesMansLine: a voice file of his. The videos are in the folders that DamScreensClipDir and DamClipDir name in the
// ScreenPresence.ini beside the program.
void TestDamScreens(const std::string& yesMansLine);

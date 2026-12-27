// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Films for people to look at, not a test: the random glitches of the robots' screens, for the page of the downloads
// and to judge them. The pictures look as they do on a robot's glass in the game: with round corners, and as bright.
#pragma once

#include <string>

// The three ways in which a picture rolls, or its light drops, one after the other: roll.mp4 or light.mp4, with 60
// pictures a second. faceFile: one of those beside the program.
void FilmGlitchShapes(const std::wstring& faceFile, bool isLight);

// Victor, Jane, a policeman and a soldier beside each other, each with random glitches at times of its own, as in the
// game: glitches.mp4, with 50 pictures a second. Says when which glitch comes on which robot. number: another one gives
// other glitches.
void FilmRobotsWithGlitches(double seconds, int number);

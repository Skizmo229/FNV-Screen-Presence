// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Films of what a test sees, for people to look at: nothing is checked with them. ffmpeg has to be on the path; without
// it there is no film, and the test goes on. They are written into the folder in which the test runs.
#pragma once

#include "picture.h"

#include <cstdio>
#include <string>

// How the pictures of a film are to be shown.
enum class FilmLook
{
	kAsTheyAre,
	kAsInTheGame  // the game shows a robot's screen about twice as light as its texture is
};

class Film
{
public:
	Film() = default;

	// file: its name, with ".mp4". All pictures have to have this size.
	Film(const std::string& file, int width, int height, double picturesPerSecond,
	     FilmLook look = FilmLook::kAsTheyAre);
	Film(Film&& other) noexcept;
	Film& operator=(Film&& other) noexcept;
	~Film() { Close(); }

	// Adds a picture.
	void Add(const Picture& picture);

	// Completes the file. Waits for ffmpeg.
	void Close();

private:
	FILE* ffmpeg_ = nullptr;
};

// Writes a single picture. file: its name, with ".png".
void SavePicture(const std::string& file, const Picture& picture, FilmLook look = FilmLook::kAsTheyAre);

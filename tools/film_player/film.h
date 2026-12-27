// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// A film that is being made, and the list of what happens in it.
#pragma once

#include "video/media_time.h"
#include "video/pixels.h"

#include <cstdio>
#include <string>

// Pictures that go through ffmpeg into an .mp4 file.
class Film
{
public:
	static constexpr int kPicturesPerSecond = 50;
	static constexpr MediaTime kPictureTime = kSecond / kPicturesPerSecond;

	// width, height: of the pictures that Add() gets; in the film they are filmWidth wide.
	Film(const std::wstring& path, int width, int height, int filmWidth);
	~Film();  // waits until the film is finished
	Film(const Film&) = delete;
	Film& operator=(const Film&) = delete;

	// Adds the next picture, BGRX. One of another size is left out.
	void Add(const PixelBuffer& picture);

	// How long the film is so far.
	double Seconds() const { return static_cast<double>(pictures_) / kPicturesPerSecond; }

private:
	size_t pictureBytes_;
	FILE* ffmpeg_;
	int pictures_ = 0;
};

// What happens at which second of a film: a table beside it, with the same name and the ending .csv.
class EventList
{
public:
	explicit EventList(const std::wstring& film);
	~EventList();
	EventList(const EventList&) = delete;
	EventList& operator=(const EventList&) = delete;

	// what: a clip, for example; happens: "chosen", "heard", "shown", ...
	void Add(double second, const std::string& happens, const std::string& what = {});

private:
	FILE* file_;
};

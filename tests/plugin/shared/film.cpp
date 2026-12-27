// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See film.h. ffmpeg gets the pictures through a pipe.
#include "film.h"

#include <utility>

namespace
{
	// How much lighter than its texture a screen looks in the game. Measured on screenshots.
	constexpr const char* kGameLook =
		" -vf \"format=gbrp,lutrgb=r='min(val*2.1,255)':g='min(val*2.1,255)':b='min(val*2.1,255)'\"";

	constexpr const char* kVideoOptions = " -c:v libx264 -preset veryfast -crf 16 -pix_fmt yuv420p";

	FILE* StartFfmpeg(int width, int height, const std::string& rate, FilmLook look, const std::string& output)
	{
		std::string command = "ffmpeg -v error -y -f rawvideo -pix_fmt bgr0 -s " + std::to_string(width) + "x" +
		                      std::to_string(height) + rate + " -i -";
		if (look == FilmLook::kAsInTheGame)
			command += kGameLook;
		return _popen((command + output).c_str(), "wb");
	}

	std::string InQuotes(const std::string& file)
	{
		return " \"" + file + "\"";
	}
}

Film::Film(const std::string& file, int width, int height, double picturesPerSecond, FilmLook look) :
	ffmpeg_(StartFfmpeg(width, height, " -r " + std::to_string(picturesPerSecond), look,
	        kVideoOptions + InQuotes(file)))
{
}

Film::Film(Film&& other) noexcept : ffmpeg_(std::exchange(other.ffmpeg_, nullptr))
{
}

Film& Film::operator=(Film&& other) noexcept
{
	std::swap(ffmpeg_, other.ffmpeg_);
	return *this;
}

void Film::Add(const Picture& picture)
{
	if (ffmpeg_)
		fwrite(picture.points.data(), 1, picture.points.size(), ffmpeg_);
}

void Film::Close()
{
	if (ffmpeg_)
		_pclose(ffmpeg_);
	ffmpeg_ = nullptr;
}

void SavePicture(const std::string& file, const Picture& picture, FilmLook look)
{
	FILE* ffmpeg = StartFfmpeg(picture.width, picture.height, "", look, " -frames:v 1" + InQuotes(file));
	if (!ffmpeg)
		return;
	fwrite(picture.points.data(), 1, picture.points.size(), ffmpeg);
	_pclose(ffmpeg);
}

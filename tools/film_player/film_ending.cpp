// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Films Mr. House's face around the end of a line: "ending" of film_player.cpp.
#include "film.h"
#include "scenes.h"
#include "util/log.h"

#include <cstdio>
#include <cstring>
#include <cwchar>

namespace
{
	// Where his face is in the picture.
	constexpr int kFaceLeft = 514;
	constexpr int kFaceTop = 120;
	constexpr int kFaceWidth = 700;
	constexpr int kFaceHeight = 900;
	constexpr int kFaceFilmWidth = 448;

	// What is filmed: the last words, and then long enough to see him go on with the idle.
	constexpr double kSecondsBefore = 1.5;
	constexpr double kSecondsAfter = 6.5;

	PixelBuffer FaceOf(const ClipPlayer& player)
	{
		constexpr size_t kRowBytes = kFaceWidth * kBytesPerPixel;
		PixelBuffer face(kFaceHeight * kRowBytes);
		for (int row = 0; row < kFaceHeight; ++row)
		{
			const size_t first = static_cast<size_t>(kFaceTop + row) * player.Width() + kFaceLeft;
			memcpy(&face[row * kRowBytes], &player.Pixels()[first * kBytesPerPixel], kRowBytes);
		}
		return face;
	}
}

int FilmEnding(ClipPlayer& player, const std::wstring& film, const std::vector<std::wstring>& arguments)
{
	const std::wstring& clip = arguments[0];
	const double cutOffAfter = arguments.size() > 1 ? _wtof(arguments[1].c_str()) : 0;
	if (!player.Library().Has(clip))
	{
		printf("there is no clip %s\n", Narrow(clip).c_str());
		return 1;
	}
	Film output(film, kFaceWidth, kFaceHeight, kFaceFilmWidth);
	const double lineEnds = cutOffAfter ? cutOffAfter : player.Library().VoiceSeconds(clip);
	MediaTime now = 0;
	player.Play(clip);
	while (player.Current() != clip)
	{
		TickWhenReady(player, now);
		now += Film::kPictureTime;
	}
	const MediaTime start = now - Film::kPictureTime;
	bool isCutOff = false;
	for (; now < start + FromSeconds(lineEnds + kSecondsAfter); now += Film::kPictureTime)
	{
		TickWhenReady(player, now);
		if (cutOffAfter && !isCutOff && now >= start + FromSeconds(cutOffAfter))
		{
			player.Settle(now);
			isCutOff = true;
		}
		if (now >= start + FromSeconds(lineEnds - kSecondsBefore) && player.Width() >= kFaceLeft + kFaceWidth)
			output.Add(FaceOf(player));
	}
	return 0;
}

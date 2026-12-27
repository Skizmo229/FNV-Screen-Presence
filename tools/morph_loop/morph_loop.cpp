// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Joins the end of a loop of video to its beginning, so that it repeats without a jump. The house tools run it for the
// rests of Mr. House (tools/screenpresence/house/morphing.py); the pictures between are made by the same code that
// moves him in the game (face_morph.h).
//
//     morph_loop.exe <width> <height> <count>
//
// Reads from the standard input, count times, a picture of the end and the picture of the beginning that it has to turn
// into, and writes count pictures that lead from the one to the other while both go on. All of them are raw: blue,
// green, red and an unused byte for each pixel, from the top down. Ends with 0 if all went well, 2 if the numbers are
// wrong, and 1 if the pictures end too soon or can't be written.
#include "../../plugin/ScreenPresence/src/video/easing.h"
#include "../../plugin/ScreenPresence/src/video/face_morph.h"
#include "../../plugin/ScreenPresence/src/video/pixels.h"

#include <windows.h>

#include <fcntl.h>
#include <io.h>

#include <cstdio>
#include <cstdlib>

namespace
{
	constexpr DWORD kPollMs = 1;

	bool Read(PixelBuffer& picture)
	{
		return fread(picture.data(), picture.size(), 1, stdin) == 1;
	}

	bool Write(const PixelBuffer& picture)
	{
		return fwrite(picture.data(), picture.size(), 1, stdout) == 1;
	}

	// The picture that far on the way from one to the other, 0 to 1. The movement is worked out anew each time, because
	// both go on.
	PixelBuffer Between(const PixelBuffer& from, const PixelBuffer& to, int width, int height, float way)
	{
		FaceMorph morph;
		morph.Begin(from, to, width, height);
		while (!morph.MovementKnown())
			Sleep(kPollMs);
		morph.Ask(to, way);
		PixelBuffer picture;
		while (!morph.Take(picture))
			Sleep(kPollMs);
		return picture;
	}
}

int main(int argc, char** argv)
{
	const int width = argc == 4 ? atoi(argv[1]) : 0;
	const int height = argc == 4 ? atoi(argv[2]) : 0;
	const int count = argc == 4 ? atoi(argv[3]) : -1;
	if (width < FaceMovement::kCell || height < FaceMovement::kCell || count < 0)  // smaller ones have no movement
	{
		fprintf(stderr, "usage: morph_loop.exe <width> <height> <count>\n");
		return 2;
	}
	_setmode(_fileno(stdin), _O_BINARY);
	_setmode(_fileno(stdout), _O_BINARY);
	PixelBuffer end(static_cast<size_t>(width) * height * kBytesPerPixel);
	PixelBuffer beginning(end.size());
	for (int i = 0; i < count; ++i)
	{
		if (!Read(end) || !Read(beginning))
		{
			fprintf(stderr, "morph_loop: the input ends before picture %d of %d\n", i + 1, count);
			return 1;
		}
		const float way = Ease(static_cast<float>(i + 1) / static_cast<float>(count + 1));
		if (!Write(Between(end, beginning, width, height, way)))
		{
			fprintf(stderr, "morph_loop: can't write picture %d of %d\n", i + 1, count);
			return 1;
		}
	}
	return 0;
}

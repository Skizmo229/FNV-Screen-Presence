// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Tool: says how far Mr. House has to move from one picture to another, as the plugin would move him
// (video/face_morph.h). `way-back` of the tools (tools/screenpresence/house/way_back.py) uses it to find the clips that
// end far from his idle.
//
//     face_distance.exe <width> <height>
//
// stdin:  pictures of that size, BGRX: first the one that he has to get to, then those that he comes from.
// stdout: a line for each of those: the farthest that anything moves, and how far the tenth of the picture goes that
//         moves most, both in pixels.
#include "video/face_morph.h"
#include "video/pixels.h"

#include <windows.h>

#include <fcntl.h>
#include <io.h>

#include <cstdio>
#include <cstdlib>

namespace
{
	bool ReadPicture(PixelBuffer& picture)
	{
		return fread(picture.data(), 1, picture.size(), stdin) == picture.size();
	}

	void TellDistance(const PixelBuffer& from, const PixelBuffer& to, int width, int height)
	{
		FaceMorph morph;
		morph.Begin(from, to, width, height);
		while (!morph.MovementKnown())
			Sleep(1);
		printf("%.1f %.2f\n", morph.FarthestPixels(), morph.MeanPixels());
		fflush(stdout);  // the other side waits for it before it sends the next picture
	}
}

int main(int argc, char** argv)
{
	const int width = argc == 3 ? atoi(argv[1]) : 0;
	const int height = argc == 3 ? atoi(argv[2]) : 0;
	if (width <= 0 || height <= 0)
	{
		fprintf(stderr, "usage: face_distance.exe <width> <height>, with the pictures as input\n");
		return 2;
	}
	_setmode(_fileno(stdin), _O_BINARY);
	PixelBuffer to(static_cast<size_t>(width) * height * kBytesPerPixel);
	PixelBuffer from(to.size());
	if (!ReadPicture(to))
		return 1;
	while (ReadPicture(from))
		TellDistance(from, to, width, height);
	return 0;
}

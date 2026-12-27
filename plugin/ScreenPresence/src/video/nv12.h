// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Turns the pictures of Windows' video decoder into the ones that Direct3D takes. video_file.cpp uses it: Media
// Foundation's own conversion managed only about 30 pictures a second at 1728 x 1080 in a 32-bit program.
#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>

// A picture in the format NV12: a plane with one byte of brightness for each pixel, and right below it a plane with one
// pair of colour bytes for each square of two by two pixels. The video is a part of it.
struct Nv12Picture
{
	const uint8_t* firstRow = nullptr;
	ptrdiff_t pitch = 0;       // bytes from one row to the next, in both planes
	UINT32 brightnessRows = 0;  // rows of the first plane; there can be more than the video has: 1088 for 1080
	UINT32 left = 0;           // where the video begins
	UINT32 top = 0;
	UINT32 width = 0;          // the size of the video
	UINT32 height = 0;
};

// Writes the video as blue, green, red and 255 for each pixel, from the top down, without gaps between the rows.
void ConvertNv12(const Nv12Picture& picture, uint8_t* pixels);

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// How the pictures of the videos lie in memory.
#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

// A picture: blue, green, red and one unused byte for each pixel, row after row from the top down, without gaps.
using PixelBuffer = std::vector<uint8_t>;

constexpr size_t kBytesPerPixel = 4;

// Reads an uncompressed bitmap file with 24 or 32 bits per pixel. False if it isn't there or isn't one.
bool LoadBmp(const std::wstring& path, PixelBuffer& pixels, UINT& width, UINT& height);

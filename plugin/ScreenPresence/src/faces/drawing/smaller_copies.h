// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The smaller copies of a picture that the graphics card shows from further away. Pictures are rows of 4 bytes for each
// point: blue, green, red, and one that isn't used.
#pragma once

#include <cstddef>
#include <cstdint>

namespace face
{
constexpr int kBytesPerPoint = 4;

// How many bytes a square picture and all its smaller copies take, down to 1 x 1.
size_t BytesWithCopies(int size);

// Fills in the smaller copies behind a square picture. picture: BytesWithCopies(size) bytes, of which the first
// size * size points are there.
void MakeSmallerCopies(uint8_t* picture, int size);

// The same for a picture of any shape, for so many levels: the picture itself and levels - 1 copies.
size_t BytesOfLevels(int width, int height, int levels);
void MakeSmallerCopies(uint8_t* picture, int width, int height, int levels);

// Makes a picture half as wide and half as high. half: another place in memory.
void HalvePicture(const uint8_t* picture, int width, int height, uint8_t* half);
}

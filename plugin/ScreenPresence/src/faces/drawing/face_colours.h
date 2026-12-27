// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The colours of a face. Everything is drawn in greys; the last step looks up the colour of each brightness here, in
// one of two tables: the usual one, and the one of an alert.
#pragma once

#include "../face_limits.h"

#include <cstdint>

namespace face
{
struct FaceFile;

struct FaceColours
{
	// For each tone (brightness times kTonesPerBrightness): 0xFFRRGGBB.
	uint32_t calm[kToneCount];
	uint32_t red[kToneCount];

	const uint32_t* Table(bool isRed) const { return isRed ? red : calm; }
};

// brightness: from the settings; 1 is as light as the game's own picture.
void MakeColours(const FaceFile& face, double brightness, FaceColours& colours);
}

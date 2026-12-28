// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The colours of a face. Everything is drawn in greys; the last step looks up the colour of each brightness here, in
// one of two tables: the one for when all is calm, and the one of an alert. The settings may give the first one another
// colour; an alert is always red.
#pragma once

#include "../face_limits.h"
#include "../face_look.h"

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

void MakeColours(const FaceFile& face, const FaceLook& look, FaceColours& colours);
}

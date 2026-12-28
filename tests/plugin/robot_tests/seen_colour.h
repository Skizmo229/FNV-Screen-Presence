// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Which of the colours of the settings a screen has.
#pragma once

#include "settings/config.h"
#include "shared/picture.h"

enum class SeenColour
{
	kGrey,
	kAmber,
	kGreen,
	kBlue,
	kViolet  // the custom colour that the settings begin with
};

bool IsInColour(const Picture& seen, SeenColour colour);

// Has a setting choose that colour. kGrey: as in the game.
void Choose(ColourChoice& setting, SeenColour colour);

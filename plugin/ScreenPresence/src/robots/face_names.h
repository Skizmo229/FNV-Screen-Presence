// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Whose face a robot has, by the name of the picture on its screen, and which colour its screen has by the settings.
#pragma once

#include "../settings/config.h"

// The name of a face: the first word of its file, such as "police" for ...\securitron\police_neutral.dds.
struct FaceName
{
	char text[24];

	bool operator==(const FaceName& other) const;
};

// Takes the name out of the path of a picture. False if it has none.
bool ReadFaceName(const char* path, FaceName& name);

// The setting of the colour of a robot with this face. One whose face isn't drawn, or isn't known, has the game's own
// picture, with the usual colour.
const ColourChoice& ColourOf(const FaceName& name);

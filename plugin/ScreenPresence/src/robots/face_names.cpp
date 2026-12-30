// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See face_names.h.
#include "face_names.h"

#include <cctype>
#include <cstddef>
#include <cstring>

namespace
{
	// Whose screens may have another colour.
	struct ColouredFace
	{
		const char* name;
		bool Config::*isDrawn;
		ColourChoice Config::*colour;
	};
	constexpr ColouredFace kColouredFaces[] = {
		{"victor", &Config::victor, &Config::victorColour},
		{"jane", &Config::jane, &Config::janeColour},
		{"marilyn", &Config::marilyn, &Config::marilynColour},
		{"police", &Config::police, &Config::policeColour},
		{"infantry", &Config::army, &Config::armyColour},
		{"yesman", &Config::yesMan, &Config::yesManColour},
		// Old World Blues
		{"muggy", &Config::muggy, &Config::muggyColour},
		{"beserksecuritron", &Config::brokenRobots, &Config::brokenRobotsColour},
		{"nullsecuritron", &Config::brokenRobots, &Config::brokenRobotsColour},
	};
}

bool FaceName::operator==(const FaceName& other) const
{
	return !strcmp(text, other.text);
}

bool ReadFaceName(const char* path, FaceName& name)
{
	const char* fileName = strrchr(path, '\\');
	const char* end = fileName ? strchr(fileName, '_') : nullptr;
	if (!end || end - fileName >= static_cast<ptrdiff_t>(sizeof(name.text)))
		return false;
	int length = 0;
	for (const char* letter = fileName + 1; letter < end; ++letter)
		name.text[length++] = static_cast<char>(tolower(static_cast<unsigned char>(*letter)));
	name.text[length] = 0;
	return true;
}

const ColourChoice& ColourOf(const FaceName& name)
{
	static const ColourChoice kNoChoice;
	for (const ColouredFace& face : kColouredFaces)
		if (!strcmp(name.text, face.name) && g_config.*face.isDrawn)
			return g_config.*face.colour;
	return kNoChoice;
}

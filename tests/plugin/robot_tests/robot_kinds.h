// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The kinds of robots of which there are many, and what a test has to know of each: which pictures it has in the game,
// and where on its screen something can be told from what is seen. And the voices with which the tests let robots talk.
#pragma once

#include "settings/config.h"
#include "shared/picture.h"

#include <string>

// Voice files, without folder and extension; the runner hands them over (plugin_tests.py). No sound is needed, only
// their names.
struct Voices
{
	std::string line;           // of the robot that is tested
	double lineSeconds = 0;     // how long that takes
	std::string anotherLine;    // of the same robot
	std::string somebodyElses;  // a line that this robot never says
};

struct RobotKind
{
	const char* name;                  // on the command line
	const char* voiceFolder;
	const char* picture;               // on its screen in the game
	const char* alertPicture;          // the one that scripts of the game put there for a fight; null: there is none
	const char* otherPicture;          // of another kind that stands beside them
	const wchar_t* faceFile;
	bool Config::*isOn;                // the setting that switches this kind on,
	bool Config::*areOthersOn;         // and the one of the other kind
	RECT mouth;                        // on a screen of kSeenSize
	Channel mouthChannel;              // in which it is seen best
	RECT eyes;
	ColourChoice Config::*colour = nullptr;  // the setting of the colour of their screens
	bool isBroken = false;             // its picture never holds still: nothing can be said about its mouth
	bool hasSiren = false;             // it chirps when something alerts it, and when a fight begins
	bool waitsWithOtherMouths = false; // not only with a shut one
	bool smokes = false;
};

// Null if there is none with this name.
const RobotKind* FindRobotKind(const std::string& name);

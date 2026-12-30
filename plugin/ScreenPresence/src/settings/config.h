// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The settings, as ScreenPresence.ini says. The members have the names of the settings; docs/SETTINGS.md says what each
// one does. The values here are the usual ones; a test compares them with the ScreenPresence.ini that is shipped.
#pragma once

#include "../faces/face_look.h"

#include <string>

// The colour of somebody's screens.
struct ColourChoice
{
	enum Which
	{
		kNone,       // for one kind of robot: as in the game; for all of them: each kind has its own
		kAmber,
		kGreen,
		kBlue,
		kCustom,
		kAllAsInGame  // only for all of them
	};

	int which = kNone;
	int red = 190;  // the custom one, from 0 to 255
	int green = 120;
	int blue = 255;
};

struct Config
{
	// Mr. House's videos
	bool autoPlay = true;    // he follows the conversations of the game
	int videoDelayMs = 0;    // the picture is shown this much later than the sound
	std::wstring clipFolder;
	std::wstring audioFolder;  // his voice as WAV files, for playing his lines by key
	int playKey = 0;         // for development: plays the next speech; 0 = no key
	int stopKey = 0;
	std::string textureName = "nvpenthousemetalconsolescreenhouse.dds";

	// Whose faces are drawn
	bool victor = true;
	bool jane = true;
	bool marilyn = true;
	bool police = true;
	bool army = true;
	bool yesMan = true;
	bool muggy = true;
	bool brokenRobots = true;

	// The colours of their screens; which one counts says ScreenColourOf
	ColourChoice allColours;
	ColourChoice victorColour;
	ColourChoice janeColour;
	ColourChoice marilynColour;
	ColourChoice policeColour;
	ColourChoice armyColour;
	ColourChoice yesManColour;
	ColourChoice muggyColour;
	ColourChoice brokenRobotsColour;

	// How they behave
	bool eyesFollow = true;      // the eyes follow the player
	bool suspicious = true;      // they look around with narrowed eyes when something has alerted them
	bool victorAllLines = true;  // the game may choose from all of Victor's lines in a fight
	bool redAlert = true;        // red while they fight
	bool siren = true;
	int sirenVolume = 100;       // percent
	std::string sirenSounds = "6";  // which of the game's eight sirens, as digits
	bool hitFlinch = true;
	bool heavyHits = true;       // a hit that takes a lot of life makes the picture glitch
	int heavyHitPercent = 20;    // that is a lot
	bool lowHealth = true;       // so does little life that is left, again and again
	int lowHealthPercent = 30;   // that is little
	bool crackedGlass = true;    // the glass breaks when the screen itself is hit
	bool pulseScramble = true;   // snow after a hit by a pulse weapon
	int pulseSeconds = 2;
	bool deathScreen = true;     // the screen goes off like an old television
	bool reboot = true;          // snow while a script gives a robot another face
	int rebootSeconds = 2;
	bool smoke = true;

	// Effects on the screens
	bool screenEffects = true;   // off: nothing flickers, slips, tears, rolls or snows, whatever the others say
	bool screenGlitches = true;  // the random glitches of the robots' pictures
	bool glitchSlips = true;
	bool glitchRolls = true;
	bool glitchLights = true;
	int glitchFrom = 16;         // seconds from one to the next: at least
	int glitchTo = 24;           // and at most
	bool originalGlitches = false;  // the rolls and the flicker of the game's own idle movements
	int glitchStrength = 100;    // percent
	int glitchLength = 100;      // percent
	int crackleVolume = 100;     // percent
	bool hitRolls = true;        // the picture rolls when a robot is hit on the head
	bool redAlertTear = true;    // the picture tears while it changes its colour
	int brokenGlitches = 100;    // how badly the broken robots' pictures slip, percent
	int crtGlass = 100;          // the curved glass of the robots' screens, percent
	int scanLines = 50;          // on the robots' screens, percent
	bool glassFollows = true;    // the light of the glass changes as the player walks around it
	bool glassShine = true;      // the reflection on the glass

	// The penthouse
	bool penthouseCameras = true;  // the small screens show moving cameras
	bool cameraPan = true;
	int cameraNoise = 100;       // percent
	int cameraSwitchEvery = 4;   // seconds, on average; 0 = never
	int cameraLostEvery = 20;    // seconds, on average, until one shows only snow for a moment; 0 = never
	bool bigScreenRolls = true;
	int bigScreenRollEvery = 15;  // seconds
	int bigScreenFlicker = 100;  // percent of the original
	bool bigScreenLine = true;   // the light line that runs down over the picture
	int bigScreenGlass = 100;    // percent
	int bigScreenScanLines = 50;  // percent
	bool jumpGlitches = true;    // a glitch hides the jump from one of Mr. House's videos to another
	int jumpGlitchFrom = 100;    // how big a jump has to be, percent of the usual; 0 = always
};

extern Config g_config;

// The colour that this kind of robot has now: that of all of them, or else its own. own: one of g_config.
face::ScreenColour ScreenColourOf(const ColourChoice& own);

// Reads ScreenPresence.ini into g_config, and writes to the log what it says.
void LoadConfig();

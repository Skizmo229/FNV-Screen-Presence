// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// settings/config.h: what LoadConfig() makes of a ScreenPresence.ini.
#include "unit_tests.h"

#include "glass/glass_shape.h"
#include "settings/config.h"
#include "shared/checks.h"
#include "temporary_folder.h"
#include "util/paths.h"

#include <string>

namespace
{
	// Reads this text as if it were ScreenPresence.ini.
	Config ReadSettings(const std::string& settings)
	{
		const TemporaryFolder folder;
		folder.Write("ScreenPresence.ini", "[ScreenPresence]\n" + settings);
		g_otherSettingsFile = folder.Path() + L"\\ScreenPresence.ini";
		LoadConfig();
		WritePrivateProfileStringW(nullptr, nullptr, nullptr, g_otherSettingsFile.c_str());  // Windows forgets the file
		g_otherSettingsFile.clear();
		return g_config;
	}

	void SettingsThatAreMissing()
	{
		const Config usual;
		const Config read = ReadSettings("Smoke=0\n");
		Check(!read.smoke, "a setting that is in the file counts");
		Check(read.victor == usual.victor && read.originalGlitches == usual.originalGlitches &&
		          read.sirenVolume == usual.sirenVolume && read.glitchFrom == usual.glitchFrom &&
		          read.bigScreenRollEvery == usual.bigScreenRollEvery && read.sirenSounds == usual.sirenSounds &&
		          read.textureName == usual.textureName,
		      "what isn't in the file keeps its usual value");
		Check(ReadSettings("GlitchFrom=\n").glitchFrom == usual.glitchFrom,
		      "a setting without a value keeps its usual one");
	}

	void NumbersAreHeldWithinTheirLimits()
	{
		const Config high = ReadSettings("SirenVolume=9999\nRebootSeconds=60\nVideoDelayMs=99999\n");
		Check(high.sirenVolume == 200 && high.rebootSeconds == 10 && high.videoDelayMs == 10000,
		      "a number that is too high is set to the highest one allowed");
		const Config low = ReadSettings("SirenVolume=-5\nRebootSeconds=0\nVideoDelayMs=-99999\n");
		Check(low.sirenVolume == 0 && low.rebootSeconds == 1 && low.videoDelayMs == -10000,
		      "a number that is too low is set to the lowest one allowed");
		const Config colours = ReadSettings("VictorColor=9\nJaneColor=-1\nAllColor=9\nVictorRed=300\nVictorBlue=-7\n");
		Check(colours.victorColour.which == ColourChoice::kCustom && colours.janeColour.which == ColourChoice::kNone &&
		          colours.allColours.which == ColourChoice::kAllAsInGame && colours.victorColour.red == 255 &&
		          colours.victorColour.blue == 0,
		      "the colour of a screen is always one of the list, and each part of a custom one a byte");
	}

	void ColoursOfScreens()
	{
		const char* const kOwn = "VictorColor=4\nVictorRed=10\nVictorGreen=20\nVictorBlue=30\nJaneColor=1\n";
		ReadSettings(kOwn);
		Check(ScreenColourOf(g_config.victorColour) == face::ScreenColour{false, 10, 20, 30} &&
		          ScreenColourOf(g_config.janeColour) == face::kAmberScreen &&
		          ScreenColourOf(g_config.armyColour) == face::kUsualScreen,
		      "the colour of a screen: a custom one, one with a name, or the usual one");
		ReadSettings(std::string(kOwn) + "AllColor=3\n");
		Check(ScreenColourOf(g_config.victorColour) == face::kBlueScreen &&
		          ScreenColourOf(g_config.armyColour) == face::kBlueScreen,
		      "a colour for all counts for everybody");
		ReadSettings(std::string(kOwn) + "AllColor=5\n");
		Check(ScreenColourOf(g_config.victorColour) == face::kUsualScreen, "and so does \"as in the game\" for all");
	}

	void SettingsThatBelongTogether()
	{
		const Config noEffects = ReadSettings("ScreenEffects=0\nJumpGlitches=1\nCameraNoise=100\n");
		Check(!noEffects.jumpGlitches && !noEffects.screenGlitches && !noEffects.bigScreenRolls &&
		          !noEffects.cameraNoise && noEffects.smoke && noEffects.crtGlass,
		      "ScreenEffects=0 switches off all that flickers, whatever the others say, and nothing else");
		Check(!ReadSettings("SirenSounds=9x\n").siren, "no siren without one of the eight sounds");
		Check(ReadSettings("SirenSounds=1, 8 and 9\n").sirenSounds == "18", "the sirens are the digits 1 to 8");
		Check(!ReadSettings("SirenVolume=0\n").siren, "no siren at volume 0");
		ReadSettings("CrtGlass=50\nScanLines=0\nBigScreenGlass=0\nBigScreenScanLines=70\n");
		Check(crt_glass::LookOf(crt_glass::kRobotScreen) == crt_glass::Look{50, 0} &&
		          crt_glass::LookOf(crt_glass::kBigScreen) == crt_glass::Look{0, 70},
		      "the glass is as strong as the settings say, and so are the scan lines");
	}
}

void TestConfig()
{
	SettingsThatAreMissing();
	NumbersAreHeldWithinTheirLimits();
	ColoursOfScreens();
	SettingsThatBelongTogether();
}

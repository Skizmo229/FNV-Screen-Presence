// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// ScreenPresence.ini as it is delivered: it says what the program would do without it. And the one switch in it for
// everything that flickers.
#include "effects_test.h"

#include "settings/config.h"
#include "shared/checks.h"
#include "shared/files.h"

namespace
{
	bool HasUsualGlitches(const Config& read, const Config& usual)
	{
		return read.glitchStrength == usual.glitchStrength && read.glitchLength == usual.glitchLength &&
		       read.glitchFrom == usual.glitchFrom && read.glitchTo == usual.glitchTo &&
		       read.glitchSlips == usual.glitchSlips && read.glitchRolls == usual.glitchRolls &&
		       read.glitchLights == usual.glitchLights && read.originalGlitches == usual.originalGlitches &&
		       read.hitRolls == usual.hitRolls && read.crackleVolume == usual.crackleVolume &&
		       read.brokenGlitches == usual.brokenGlitches && read.jumpGlitches == usual.jumpGlitches &&
		       read.jumpGlitchFrom == usual.jumpGlitchFrom;
	}

	bool HasUsualGlass(const Config& read, const Config& usual)
	{
		return read.crtGlass == usual.crtGlass && read.bigScreenGlass == usual.bigScreenGlass &&
		       read.scanLines == usual.scanLines && read.bigScreenScanLines == usual.bigScreenScanLines &&
		       read.glassFollows == usual.glassFollows && read.glassShine == usual.glassShine;
	}

	bool HasUsualColours(const Config& read, const Config& usual)
	{
		for (ColourChoice Config::*colour :
		     {&Config::allColours, &Config::victorColour, &Config::janeColour, &Config::marilynColour,
		      &Config::policeColour, &Config::armyColour, &Config::yesManColour, &Config::muggyColour,
		      &Config::brokenRobotsColour})
		{
			const ColourChoice& now = read.*colour;
			const ColourChoice& before = usual.*colour;
			if (now.which != before.which || now.red != before.red || now.green != before.green ||
			    now.blue != before.blue)
				return false;
		}
		return true;
	}

	bool HasUsualStates(const Config& read, const Config& usual)
	{
		return read.smoke == usual.smoke && read.redAlertTear == usual.redAlertTear &&
		       read.hitFlinch == usual.hitFlinch && read.heavyHits == usual.heavyHits &&
		       read.heavyHitPercent == usual.heavyHitPercent && read.lowHealth == usual.lowHealth &&
		       read.lowHealthPercent == usual.lowHealthPercent && read.deathScreen == usual.deathScreen &&
		       read.rebootSeconds == usual.rebootSeconds;
	}

	bool HasUsualPenthouse(const Config& read, const Config& usual)
	{
		return read.cameraPan == usual.cameraPan && read.cameraNoise == usual.cameraNoise &&
		       read.cameraSwitchEvery == usual.cameraSwitchEvery && read.cameraLostEvery == usual.cameraLostEvery &&
		       read.bigScreenRolls == usual.bigScreenRolls && read.bigScreenRollEvery == usual.bigScreenRollEvery &&
		       read.bigScreenFlicker == usual.bigScreenFlicker && read.bigScreenLine == usual.bigScreenLine;
	}

	bool IsEverythingThatFlickersOff(const Config& read)
	{
		return !read.screenGlitches && !read.originalGlitches && !read.hitRolls && !read.redAlertTear &&
		       !read.heavyHits && !read.lowHealth && !read.reboot && !read.bigScreenRolls && !read.bigScreenLine &&
		       !read.jumpGlitches && !read.brokenGlitches && !read.cameraNoise && !read.cameraLostEvery &&
		       !read.bigScreenFlicker;
	}
}

void TestUsualSettings()
{
	const Config before = g_config;
	{
		OwnSettings settings(DeliveredSettings(), L"usual_settings.ini");
		LoadConfig();
		const Config usual;
		Check(HasUsualGlitches(g_config, usual) && HasUsualGlass(g_config, usual) && HasUsualStates(g_config, usual) &&
		          HasUsualPenthouse(g_config, usual) && HasUsualColours(g_config, usual) && g_config.screenEffects,
		      "ScreenPresence.ini has the same values as the program without it");
		settings.Set(L"ScreenEffects", L"0");
		LoadConfig();
		Check(IsEverythingThatFlickersOff(g_config) && g_config.redAlert && g_config.deathScreen && g_config.police &&
		          g_config.army,
		      "ScreenEffects=0: everything that flickers is off, whatever the others say; the faces, the red and the "
		      "screen that goes off stay");
	}
	g_config = before;
}

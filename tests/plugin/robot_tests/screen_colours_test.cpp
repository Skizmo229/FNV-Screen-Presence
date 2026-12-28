// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The colours of the robots' screens: whoever draws a picture and whatever it shows, it has the colour of the setting,
// except for the red of a fight.
#include "effects_test.h"

#include "plugin_insides.h"
#include "seen_colour.h"
#include "settings/config.h"
#include "shared/checks.h"

namespace
{
	using namespace made_up_game;

	constexpr int kLive = LifeScene::kLive;
	constexpr int kShared = LifeScene::kShared;

	void SetColour(LifeScene& scene, SeenColour colour)
	{
		Choose(g_config.*scene.kind.colour, colour);
		ApplySetting(scene, L"a colour");
	}

	void SetColourOfAll(LifeScene& scene, int which)
	{
		g_config.allColours.which = which;
		ApplySetting(scene, L"a colour");
	}

	bool AreBothIn(LifeScene& scene, SeenColour colour)
	{
		return scene.LookAt(kLive) && IsInColour(scene.seen, colour) && scene.LookAt(kShared) &&
		       IsInColour(scene.seen, colour);
	}

	void EveryColour(LifeScene& scene)
	{
		Check(AreBothIn(scene, SeenColour::kGrey), "the colour of the screens: at first they are grey");
		bool isRight = true;
		for (SeenColour colour :
		     {SeenColour::kAmber, SeenColour::kGreen, SeenColour::kViolet, SeenColour::kBlue})
		{
			SetColour(scene, colour);
			isRight = isRight && AreBothIn(scene, colour);
		}
		Check(isRight, "amber, green, blue and a colour of one's own: every robot's screen gets it at once, drawn live or not");
	}

	// At first they are blue.
	void OneColourForAll(LifeScene& scene)
	{
		SetColourOfAll(scene, ColourChoice::kAmber);
		const bool isAmber = AreBothIn(scene, SeenColour::kAmber);
		SetColourOfAll(scene, ColourChoice::kCustom);
		const bool isViolet = AreBothIn(scene, SeenColour::kViolet);
		SetColourOfAll(scene, ColourChoice::kAllAsInGame);
		const bool isGrey = AreBothIn(scene, SeenColour::kGrey);
		SetColourOfAll(scene, ColourChoice::kNone);
		Check(isAmber && isViolet && isGrey && AreBothIn(scene, SeenColour::kBlue),
		      "a colour for all robots counts more than their own, which is back when there is none for all");
	}

	void RedInFight(LifeScene& scene)
	{
		scene.SetFighting({kLive, kShared}, true);
		scene.Run(2.5);
		const bool isRed = scene.RednessOf(kLive) > 2 && scene.RednessOf(kShared) > 2;
		scene.SetFighting({kLive, kShared}, false);
		scene.Run(4);
		Check(isRed && AreBothIn(scene, SeenColour::kBlue), "a blue screen turns red in a fight, and blue after it");
	}

	void OffInColour(LifeScene& scene)
	{
		scene.SetLifeState(kShared, LifeState::kDying);
		scene.HealthOf(kShared) = 0;
		scene.Run(2.5);
		const bool isOff = insides::IsSnowOrDarkGlass(scene.Shown(kShared), face::kBlueScreen);
		scene.SetLifeState(kShared, LifeState::kAlive);
		scene.HealthOf(kShared) = 1;
		scene.Run(2);
		Check(isOff && AreBothIn(scene, SeenColour::kBlue), "one dies: its screen goes off in that colour too");
	}

	void SnowInColour(LifeScene& scene)
	{
		constexpr int kRobot = 2;
		g_config.*scene.kind.areOthersOn = true;
		g_config.reboot = true;
		scene.Run(3);
		scene.GiveOtherFace(kRobot);
		scene.Run(0.2);
		const bool snowsBlue = insides::IsSnowOrDarkGlass(scene.Shown(kRobot), face::kBlueScreen) &&
		                       scene.LookAt(kRobot) && IsInColour(scene.seen, SeenColour::kBlue);
		scene.Run(4);
		const bool isNewFaceGrey = scene.LookAt(kRobot) && IsInColour(scene.seen, SeenColour::kGrey);
		Check(snowsBlue && isNewFaceGrey,
		      "one gets another kind of face: the snow still has the old colour, the new face has its own");
		scene.GiveOwnFace(kRobot);
		scene.Run(4);
		g_config.reboot = false;
		g_config.*scene.kind.areOthersOn = false;
		scene.Run(1);
	}
}

void TestScreenColours(LifeScene& scene)
{
	EveryColour(scene);
	OneColourForAll(scene);
	if (!scene.kind.isBroken)
	{
		RedInFight(scene);
		OffInColour(scene);
		SnowInColour(scene);
	}
	SetColour(scene, SeenColour::kGrey);
	Check(AreBothIn(scene, SeenColour::kGrey), "and back to grey");
}

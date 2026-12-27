// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The settings of what a robot's screen shows for longer: the red of an alert and how it comes, the smoke of a cigar,
// the screen that goes off, and the snow before a new face.
#include "effects_test.h"

#include "plugin_insides.h"
#include "settings/config.h"
#include "shared/checks.h"

namespace
{
	using namespace made_up_game;

	constexpr int kLive = LifeScene::kLive;
	constexpr int kShared = LifeScene::kShared;

	// Begins or ends a fight, and says in how many pictures a screen was only partly red.
	int CountPartlyRed(LifeScene& scene, bool fights)
	{
		scene.SetFighting({kLive, kShared}, fights);
		int partly = 0;
		for (double passed = 0; passed < (fights ? 2.5 : 4); passed += 0.04)
		{
			scene.Run(0.04);
			for (int robot : {kLive, kShared})
			{
				const double redness = scene.RednessOf(robot);
				partly += redness > 1.25 && redness < 3;
			}
		}
		return partly;
	}

	void TestRedAlertTear(LifeScene& scene)
	{
		int tearing = CountPartlyRed(scene, true);
		tearing += CountPartlyRed(scene, false);
		g_config.redAlertTear = false;
		int changing = CountPartlyRed(scene, true);
		const bool isRed = scene.RednessOf(kLive) > 3 && scene.RednessOf(kShared) > 3;
		changing += CountPartlyRed(scene, false);
		Tell("partly red pictures: %d; with RedAlertTear=0 %d", tearing, changing);
		Check(tearing >= 6 && changing == 0 && isRed, "RedAlertTear=0: it just turns red, and grey again");
		g_config.redAlertTear = true;
	}

	// How much changes beside the cigars.
	double MeasureSmoke(LifeScene& scene)
	{
		constexpr RECT kBesideCigar = {70, 200, 130, 300};
		constexpr int kLooks = 8;
		double sum = 0;
		for (int robot : {kLive, kShared})
		{
			for (int i = 0; i < kLooks; ++i)
			{
				scene.LookAt(robot);
				const Picture before = scene.seen;
				scene.Run(0.16);
				scene.LookAt(robot);
				sum += Difference(scene.seen, before, kRed, kBesideCigar, 2);
			}
		}
		return sum / (2 * kLooks);
	}

	void TestSmoke(LifeScene& scene)
	{
		const double usual = MeasureSmoke(scene);
		g_config.smoke = false;
		ApplySetting(scene, L"Smoke");
		const double without = MeasureSmoke(scene);
		Tell("how much moves beside the cigar: %.2f, with Smoke=0 %.2f", usual, without);
		Check(usual > 0.8 && without < 0.25 * usual, "Smoke=0: no smoke, drawn live or not");
		g_config.smoke = true;
		ApplySetting(scene, L"Smoke");
	}

	void TestDeathScreen(LifeScene& scene)
	{
		g_config.deathScreen = false;
		scene.SetLifeState(kShared, LifeState::kDying);
		scene.HealthOf(kShared) = 0;
		scene.Run(2.5);
		const double brightness = scene.BrightnessOf(kShared);
		scene.SetLifeState(kShared, LifeState::kAlive);
		scene.HealthOf(kShared) = 1;
		scene.Run(1);
		Check(brightness > 25, "DeathScreen=0: his screen doesn't go off");
		g_config.deathScreen = true;
	}

	void TestRebootSeconds(LifeScene& scene)
	{
		constexpr int kRobot = 2;
		constexpr double kLongest = 8;
		g_config.*scene.kind.areOthersOn = true;
		g_config.reboot = true;
		g_config.rebootSeconds = 4;
		scene.Run(3);
		scene.GiveOtherFace(kRobot);
		const double began = TimeNow();
		scene.Run(0.04);
		while (TimeNow() - began < kLongest && insides::IsSnowOrDarkGlass(scene.Shown(kRobot)))
			scene.Run(Frames::kSeconds);
		const double seconds = TimeNow() - began;
		Tell("RebootSeconds=4: snow for %.1f s", seconds);
		Check(seconds > 3.6 && seconds < 4.5, "RebootSeconds: so long");
	}
}

void TestStateSettings(LifeScene& scene)
{
	TestRedAlertTear(scene);
	if (scene.kind.smokes)
		TestSmoke(scene);
	TestDeathScreen(scene);
	TestRebootSeconds(scene);
}

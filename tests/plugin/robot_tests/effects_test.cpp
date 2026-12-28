// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See effects_test.h.
#include "effects_test.h"

#include "faces/face_limits.h"
#include "screen_presence.h"
#include "settings/config.h"
#include "shared/checks.h"
#include "test_settings.h"

#include <memory>

void ApplySetting(LifeScene& scene, const wchar_t* setting)
{
	for (RobotGroup* group : {&g_police, &g_army, &g_berserk})
		group->Changed(setting);
	scene.Run(2.5);
}

namespace
{
	// How much the picture of a robot changes from one drawing to the next, on average.
	double MeasureUnrest(LifeScene& scene, int robot)
	{
		constexpr int kDrawings = 40;
		double sum = 0;
		scene.LookAt(robot);
		for (int i = 0; i < kDrawings; ++i)
		{
			const Picture before = scene.seen;
			scene.Run(face::kStepSeconds);
			scene.LookAt(robot);
			sum += Difference(scene.seen, before, kRed);
		}
		return sum / kDrawings;
	}

	double MeasureUnrestWith(LifeScene& scene, int brokenGlitches)
	{
		g_config.brokenGlitches = brokenGlitches;
		ApplySetting(scene, L"BrokenGlitches");
		return MeasureUnrest(scene, LifeScene::kShared);
	}
}

void TestBrokenGlitches(LifeScene& scene)
{
	const double usual = MeasureUnrest(scene, LifeScene::kShared);
	const double little = MeasureUnrestWith(scene, 30);
	const double none = MeasureUnrestWith(scene, 0);
	Tell("how much a broken one's picture changes: %.2f, with 30 %% %.2f, with 0 %% %.2f", usual, little, none);
	Check(little < 0.75 * usual && none < 0.1 * usual, "BrokenGlitches: less bad, or he holds still and only blinks");
	UseUsualSettings();
}

void TestEffects(const RobotKind& kind, const Voices& voices)
{
	const auto scene = std::make_unique<LifeScene>(kind, voices);  // too large for the stack
	scene->StandInFrontOfFirst(0, 300);
	UseUsualSettings();
	g_config.screenGlitches = false;
	g_config.eyesFollow = false;
	g_config.reboot = false;
	g_config.*kind.areOthersOn = false;
	scene->Run(3);
	TestScreenColours(*scene);
	if (kind.isBroken)
		TestBrokenGlitches(*scene);
	else
	{
		TestGlassSettings(*scene);
		TestHitSettings(*scene);
		TestStateSettings(*scene);
	}
	TestUsualSettings();
	scene->frames.TellDurations();
}

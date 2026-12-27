// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The settings of the curved glass on the robots' screens. How it looks is tested in test_glass; here it is where it
// can be seen, and that it changes only on the screen of the robot that is closest to the player.
#include "effects_test.h"

#include "settings/config.h"
#include "shared/checks.h"
#include "test_settings.h"

#include <cmath>

namespace
{
	constexpr int kLive = LifeScene::kLive;
	constexpr int kShared = LifeScene::kShared;

	// How light the left and the right edge of a picture are.
	struct Edges
	{
		double left;
		double right;

		bool IsLike(const Edges& other) const
		{
			constexpr double kSame = 3;
			return fabs(left - other.left) < kSame && fabs(right - other.right) < kSame;
		}
	};

	Edges EdgesOf(LifeScene& scene, int robot)
	{
		constexpr RECT kLeft = {48, 226, 72, 266};
		constexpr RECT kRight = {440, 226, 464, 266};
		scene.LookAt(robot);
		return {MeanBrightness(scene.seen, kGreen, kLeft), MeanBrightness(scene.seen, kGreen, kRight)};
	}
}

void TestGlassSettings(LifeScene& scene)
{
	const Edges flat = EdgesOf(scene, kLive);
	SetRobotGlass(100);
	ApplySetting(scene, L"CrtGlass");
	const Edges front = EdgesOf(scene, kLive);
	const Edges sharedFront = EdgesOf(scene, kShared);
	Tell("the edges of the picture: %.0f and %.0f; with the glass %.0f and %.0f, of another one %.0f and %.0f",
	     flat.left, flat.right, front.left, front.right, sharedFront.left, sharedFront.right);
	Check(front.left < 0.8 * flat.left && front.right < 0.8 * flat.right && fabs(front.left - sharedFront.left) < 6,
	      "CrtGlass: every robot's picture gets darker towards the edge, drawn live or not");

	// so near that no other one is closer: they stand 150 apart
	scene.StandInFrontOfFirst(-50, 60);
	scene.Run(2);
	const Edges fromRight = EdgesOf(scene, kLive);
	const Edges sharedFromRight = EdgesOf(scene, kShared);
	scene.StandInFrontOfFirst(50, 60);
	scene.Run(2);
	const Edges fromLeft = EdgesOf(scene, kLive);
	Tell("from the right as one sees it: %.0f and %.0f, the other one %.0f and %.0f; from the left %.0f and %.0f",
	     fromRight.left, fromRight.right, sharedFromRight.left, sharedFromRight.right, fromLeft.left, fromLeft.right);
	Check(fromRight.right > fromRight.left * 1.3 * front.right / front.left &&
	          fromLeft.left > fromLeft.right * 1.3 * front.left / front.right,
	      "the closest one: the side of the player gets lighter, the other one darker");
	Check(sharedFromRight.IsLike(sharedFront), "the others stay as they are");

	g_config.glassFollows = false;
	scene.Run(2);
	Check(EdgesOf(scene, kLive).IsLike(front), "GlassFollows=0: he stays as he is too");
	g_config.glassFollows = true;
	SetRobotGlass(0);
	ApplySetting(scene, L"CrtGlass");
	scene.StandInFrontOfFirst(0, 300);
	scene.Run(2);
}

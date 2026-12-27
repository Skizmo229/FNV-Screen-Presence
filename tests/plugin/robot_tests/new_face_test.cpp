// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The upgrade of the Securitrons: a script of the game gives police robots the face of soldiers. The screen snows, goes
// off and on again, and then has the new face.
#include "life_test.h"

#include "plugin_insides.h"
#include "settings/config.h"
#include "shared/checks.h"

namespace
{
	using namespace made_up_game;

	constexpr int kFirst = 2;
	constexpr int kSecond = 4;

	bool ShowsNoFace(const LifeScene& scene, int robot)
	{
		return insides::IsSnowOrDarkGlass(scene.Shown(robot));
	}

	// The game's picture of the new face, which never moves.
	bool ShowsStillNewFace(const LifeScene& scene, int robot)
	{
		return scene.Shown(robot) == scene.otherPicture.Original();
	}
}

void TestNewFace(LifeScene& scene)
{
	constexpr double kLongest = 5;
	g_config.*scene.kind.areOthersOn = true;
	scene.Run(3);
	scene.game.audio.requested.clear();
	scene.GiveOtherFace(kFirst);
	scene.GiveOtherFace(kSecond);
	scene.Run(0.04);
	const bool snowsAtOnce = ShowsNoFace(scene, kFirst) && ShowsNoFace(scene, kSecond);
	double seconds = 0;
	int stillFaces = 0;
	while (seconds < kLongest && ShowsNoFace(scene, kFirst))
	{
		scene.Run(Frames::kSeconds);
		seconds += Frames::kSeconds;
		stillFaces += ShowsStillNewFace(scene, kFirst);
	}
	scene.Run(0.3);
	Tell("snow and dark glass for %.2f s, crackles %d, the game's own picture seen %d times", seconds,
	     scene.CountCrackles(), stillFaces);
	Check(snowsAtOnce && seconds > 1.7 && seconds < 4 && !stillFaces && !ShowsStillNewFace(scene, kFirst) &&
	          scene.TextureOf(kFirst) != &scene.otherPicture,
	      "a script gives two of them another face: snow at once, then their new face, never the game's still picture");
	Check(scene.CountCrackles() == 2 && !ShowsNoFace(scene, kSecond) && scene.BrightnessOf(kSecond) > 15 &&
	          !ShowsStillNewFace(scene, kSecond),
	      "both of them, with a crackle each");
	scene.GiveOwnFace(kFirst);
	scene.GiveOwnFace(kSecond);
	scene.Run(3.5);
}

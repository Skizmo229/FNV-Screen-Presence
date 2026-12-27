// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// They die: they flinch, shut their eyes, and the screen goes off like an old television. Whoever is talking says the
// line to its end first.
#include "life_test.h"

#include "faces/face_limits.h"
#include "shared/checks.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
	using namespace made_up_game;

	constexpr int kLive = LifeScene::kLive;
	constexpr int kShared = LifeScene::kShared;
	constexpr double kStep = face::kStepSeconds;

	// How bright a screen is on average: with a face on it, and when it is off.
	constexpr double kWithFace = 25;
	constexpr double kOff = 9;

	// What was seen of a death.
	struct Death
	{
		int framesToFlinch = 0;             // after the killing hit
		int shut = 0;                       // of the five drawings after that
		std::vector<double> brightness;     // in each drawing
		double brightestLine = 0;           // in the middle of the screen, once the face is gone
	};

	// How bright the line in the middle of the screen is.
	double BrightnessOfLine(const Picture& seen)
	{
		constexpr RECT kLine = {100, 245, 400, 246};
		return MeanBrightness(seen, kGreen, kLine);
	}

	Death LetDie(LifeScene& scene, int robot)
	{
		constexpr int kMostFrames = 20;
		constexpr int kDrawings = 22;
		Death death;
		scene.SearchFurther(9);  // his head sinks
		scene.SetLifeState(robot, LifeState::kDying);
		scene.HealthOf(robot) -= 0.15f;  // not so much that his picture slips
		for (int eyes = -1; death.framesToFlinch < kMostFrames && !AreShut(eyes); ++death.framesToFlinch)
		{
			scene.Run(Frames::kSeconds);
			eyes = scene.EyesOf(robot);
		}
		for (int i = 0; i < kDrawings; ++i)
		{
			scene.Run(kStep);
			death.shut += i > 0 && i < 6 && AreShut(scene.EyesOf(robot));
			death.brightness.push_back(scene.BrightnessOf(robot));
			if (death.brightness.back() < kWithFace)
				death.brightestLine = (std::max)(death.brightestLine, BrightnessOfLine(scene.seen));
		}
		scene.SetLifeState(robot, LifeState::kDead);
		scene.SearchFurther(0);
		return death;
	}

	void TellDeath(const Death& death, const char* who)
	{
		std::string brightness;
		for (double value : death.brightness)
			brightness += " " + std::to_string(lround(value));
		Tell("%s, brightness every 0.08 s:%s; the line %.0f; before that his eyes are shut in %d of 5", who,
		     brightness.c_str(), death.brightestLine, death.shut);
	}

	bool IsAsExpected(const Death& death)
	{
		return death.brightness[4] > kWithFace && death.shut >= 4 && death.brightness[21] < kOff &&
		       death.brightestLine > 60;
	}

	void DieQuietly(LifeScene& scene)
	{
		const Death live = LetDie(scene, kLive);
		TellDeath(live, "dying, live");
		const Death shared = LetDie(scene, kShared);
		TellDeath(shared, "dying, shared");
		const int latest = (std::max)(live.framesToFlinch, shared.framesToFlinch);
		Tell("from the killing hit to the flinch: %.2f s at most", latest * Frames::kSeconds);
		Check(latest <= 5, "they flinch right when they are hit");
		Check(IsAsExpected(live) && IsAsExpected(shared),
		      "they die: they flinch and shut their eyes, then the picture shrinks to a bright line, and the glass is "
		      "dark");
		scene.Run(1);
		Check(scene.HasMomentaryDrawing(kLive) && scene.Shown(kLive) == scene.Shown(kShared) && scene.IsDrawnLive(1),
		      "both show the same dark glass, and the next one is drawn live");
	}

	void DieTalking(LifeScene& scene)
	{
		constexpr int kTalker = 1;
		scene.RememberWaiting(kTalker);
		PlayingSound* voice = scene.Say(scene.voices.line, kTalker);
		scene.Run(1);
		scene.SetLifeState(kTalker, LifeState::kDying);
		scene.HealthOf(kTalker) = 0;
		scene.Run(1);
		const double brightnessWhileTalking = scene.BrightnessOf(kTalker);
		const double opening = scene.mostOpen[kTalker];
		scene.EndVoice(voice);
		int shut = 0;
		for (int i = 0; i < 4; ++i)
		{
			scene.Run(kStep);
			shut += AreShut(scene.EyesOf(kTalker)) && scene.BrightnessOf(kTalker) > kWithFace;
		}
		scene.Run(1.4);
		const double brightnessAfter = scene.BrightnessOf(kTalker);
		Tell("after his last words he shuts his eyes (%d of 4)", shut);
		Tell("brightness with his last words %.0f, his mouth %.0f, after them %.0f", brightnessWhileTalking, opening,
		     brightnessAfter);
		Check(brightnessWhileTalking > kWithFace && opening > 8 && shut >= 2 && brightnessAfter < kOff,
		      "one dies with something to say: after that he shuts his eyes, and his screen goes off");
	}

	void ComeToAgain(LifeScene& scene)
	{
		scene.SetLifeState(kLive, LifeState::kAlive);
		scene.HealthOf(kLive) = 1;
		scene.Run(1.6);
		Check(scene.BrightnessOf(kLive) > kWithFace && !scene.HasGameTexture(kLive),
		      "one comes to again: his screen goes on again");
	}

	void LeaveTheDeadAndReturn(LifeScene& scene)
	{
		scene.WalkFarAway();
		scene.RunUnseen(4);
		Check(scene.ShowsGamePicture(kShared) && scene.ShowsGamePicture(kLive),
		      "far away: they have the game's picture back, the dead ones too");
		scene.StandInFrontOfFirst(0, 300);
		scene.Run(1.5);
		Check(scene.BrightnessOf(kShared) < kOff && scene.BrightnessOf(kLive) > kWithFace,
		      "back again: the dead one's screen is dark at once");
		for (int robot : {1, kShared})
		{
			scene.SetLifeState(robot, LifeState::kAlive);
			scene.HealthOf(robot) = 1;
		}
		scene.Run(1.5);
	}
}

void TestDying(LifeScene& scene)
{
	DieQuietly(scene);
	DieTalking(scene);
	ComeToAgain(scene);
	LeaveTheDeadAndReturn(scene);
}

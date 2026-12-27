// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Where they look: at the player, along with their own body when that turns, and around when something alerts them.
// What is to the right of a robot is on the left of its picture.
#include "life_test.h"

#include "shared/checks.h"

#include <functional>

namespace
{
	using namespace face;

	// How far a robot turns its body in its idle movement, in 11 steps.
	constexpr double kDegreesPerStep = 2.1;
	constexpr int kSteps = 10;

	// So long he is watched where he may have a passing mood in between, in which he looks elsewhere for 2.6 s at most.
	constexpr double kLongerThanMood = 5;

	void FollowPlayer(LifeScene& scene)
	{
		scene.StandInFrontOfFirst(0, 300);
		scene.Run(2.5);
		Check(!scene.HasGameTexture(0) && scene.IsDrawnLive(0),
		      "the player stands in front of the first one: he's drawn live");
		EyesSeen eyes = scene.WatchEyes(2.5, 0);
		eyes.Tell("in front of him");
		Check(eyes.Most() == kEyesOpen || eyes.Most() == kEyesWide, "his eyes are on the player");

		scene.StandInFrontOfFirst(-65, 300);
		scene.Run(0.5);
		eyes = scene.WatchEyes(kLongerThanMood, 0);
		eyes.Tell("65 degrees to his left");
		Check(eyes.Of({kEyesFarRight, kEyesNarrowRight}) >= 14,
		      "the player walks to his left: his eyes go far to the right of the picture");
		eyes = scene.WatchEyes(1, 1);
		eyes.Tell("the one beside him");
		Check(eyes.Of({kEyesFarRight, kEyesRight}) >= 7,
		      "and those of the one beside him, who shares the finished drawings");

		scene.StandInFrontOfFirst(30, 120);
		scene.Run(0.5);
		eyes = scene.WatchEyes(kLongerThanMood, 0);
		eyes.Tell("30 degrees to his right");
		Check(eyes.Of({kEyesLeft, kEyesNarrowLeft, kEyesLazyLeft}) >= 14,
		      "a little to his right: they go to the left, not so far");

		scene.StandInFrontOfFirst(170, 300);
		scene.Run(0.5);
		eyes = scene.WatchEyes(3, 0);
		eyes.Tell("behind him");
		// he looks around now and then, but not to one side all the time
		Check(eyes.Of({kEyesOpen, kEyesWide, kEyesUp}) >= 3 && eyes.Of({kEyesFarLeft, kEyesFarRight}) <= 2,
		      "behind him: he doesn't stare to a side");
	}

	// Turns the body of robot 0 from the front to its left, or back.
	void TurnBody(LifeScene& scene, bool isBack, double secondsPerStep, const std::function<void(int step)>& look = {})
	{
		for (int i = 0; i <= kSteps; ++i)
		{
			const int step = isBack ? kSteps - i : i;
			scene.robots[0].glass.TurnLeft(kDegreesPerStep * step);
			scene.Run(secondsPerStep);
			if (look)
				look(step);
		}
	}

	// He looks around, as the game's idle movement lets him: to his left by 21 degrees, three times.
	void FollowOwnBody(LifeScene& scene)
	{
		constexpr int kFarStep = 6;  // from here on his eyes have to be over there
		scene.StandInFrontOfFirst(0, 300);
		scene.Run(1);
		EyesSeen turning;
		int along = 0;   // while he turns, apart from blinks: they are on that side,
		int astray = 0;  // or anywhere else
		for (int turn = 0; turn < 3; ++turn)
		{
			if (turn > 0)
			{
				TurnBody(scene, true, 0.05);
				scene.Run(0.6);
			}
			TurnBody(scene, false, 0.06, [&](int step) {
				const int eyes = scene.EyesOf(0);
				turning.Count(eyes);
				if (step < kFarStep || eyes == kEyesShut || eyes == kEyesHalf)
					return;
				++(eyes == kEyesFarRight || eyes == kEyesRight || eyes == kEyesNarrowRight ? along : astray);
			});
		}
		const EyesSeen turned = scene.WatchEyes(kLongerThanMood, 0);
		TurnBody(scene, true, 0.05);
		scene.Run(0.4);
		const EyesSeen back = scene.WatchEyes(3, 0);  // longer than a glance to the side
		turning.Tell("while his body turns to his left");
		turned.Tell("while he looks over there");
		back.Tell("back again");
		Tell("in three turns: %d pictures with his eyes over there, %d with them elsewhere", along, astray);
		Check(along >= 6 && !astray && turning.Of({kEyesFarRight}) >= 6,
		      "his body turns: his eyes go along, far to that side");
		Check(turned.Of({kEyesFarRight, kEyesRight, kEyesHalfRight}) >= 18 && !back.Of({kEyesFarRight}) &&
		          back.Of({kEyesRight, kEyesNarrowRight}) < 31,
		      "they stay over there as long as he does, and come back with him");
	}

	void LookAroundWhenAlerted(LifeScene& scene)
	{
		constexpr double kPassingMoodLasts = 2.6;  // at most: he keeps it to its end, although something alerts him
		scene.SetAlerted({0, 2}, true);
		scene.Run(1.2 + kPassingMoodLasts);
		EyesSeen eyes = scene.WatchEyes(5, 0);
		eyes.Tell("alerted, live");
		Check(eyes.Of({kEyesNarrowLeft, kEyesNarrowRight, kEyesLazy, kEyesLazyLeft}) > 35 &&
		          eyes.Of({kEyesNarrowLeft, kEyesLazyLeft}) && eyes.Of({kEyesNarrowRight}),
		      "alerted: he narrows his eyes and scans to both sides");
		eyes = scene.WatchEyes(4, 2);
		eyes.Tell("alerted, shared drawings");
		Check(eyes.Of({kEyesNarrowLeft, kEyesNarrowRight, kEyesLazy, kEyesLazyLeft}) > 25 &&
		          eyes.Of({kEyesNarrowRight}),
		      "and so does another one that isn't drawn live");
		scene.SetAlerted({0, 2}, false);
		scene.Run(1);
		eyes = scene.WatchEyes(2, 0);
		eyes.Tell("calm again");
		Check(eyes.Most() == kEyesOpen || eyes.Most() == kEyesWide, "nothing there: he's calm again");
	}
}

void TestGaze(LifeScene& scene)
{
	FollowPlayer(scene);
	FollowOwnBody(scene);
	LookAroundWhenAlerted(scene);
}

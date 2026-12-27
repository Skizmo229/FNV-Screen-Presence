// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See death_film.h.
#include "death_film.h"

#include "group_scene.h"
#include "shared/film.h"

#include <memory>

namespace
{
	using namespace made_up_game;

	constexpr int kRobot = 0;

	struct Take
	{
		const char* file;
		float healthLeft;     // after the hit that kills him
		bool hasLastWords;
	};
	constexpr Take kTakes[] = {
		{"death_by_shot.mp4", 0.88f, false},
		{"death_by_hard_hit.mp4", 0, false},
		{"death_with_last_words.mp4", 0.88f, true},
	};

	// The screen of the robot in full size, also while it shows a smaller drawing.
	Picture FullSizeOf(const GroupScene& scene)
	{
		Picture picture;
		ReadTexture(scene.Shown(kRobot), 0, picture);
		while (picture.width < face::kPictureSize)
			picture = Doubled(picture);
		return picture;
	}

	void Shoot(GroupScene& scene, Film& film, double seconds)
	{
		for (double passed = 0; passed < seconds - 1e-6; passed += Frames::kSeconds)
		{
			scene.Run(Frames::kSeconds);
			film.Add(FullSizeOf(scene));
		}
	}

	void FilmDeath(GroupScene& scene, const Take& take)
	{
		Actor& actor = scene.robots[kRobot].actor;
		actor.SetLifeState(LifeState::kAlive);
		actor.health = 0.5f;
		actor.SetFighting(true);
		scene.Run(3);
		actor.health = 1;  // or his picture would fail again and again
		scene.Run(1.5);

		Film film(take.file, face::kPictureSize, face::kPictureSize, 1 / Frames::kSeconds, FilmLook::kAsInTheGame);
		Shoot(scene, film, 1);
		actor.SetLifeState(LifeState::kDying);
		actor.health = take.healthLeft;
		if (!take.hasLastWords)
		{
			Shoot(scene, film, 2);
			return;
		}
		PlayingSound* voice = scene.Say(scene.voices.line, kRobot);
		Shoot(scene, film, scene.voices.lineSeconds);
		scene.EndVoice(voice);
		Shoot(scene, film, 1.8);
	}
}

void FilmDeaths(const RobotKind& kind, const Voices& voices)
{
	const auto scene = std::make_unique<GroupScene>(kind, voices);  // too large for the stack
	scene->StandInFrontOfFirst(0, 300);
	scene->Run(2.5);
	for (const Take& take : kTakes)
		FilmDeath(*scene, take);
}

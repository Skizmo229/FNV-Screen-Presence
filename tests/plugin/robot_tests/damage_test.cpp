// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What makes their pictures slip: chance, a hit that takes a lot of life, and little life that is left. And how they
// flinch when something hits them.
#include "life_test.h"

#include "faces/face_limits.h"
#include "settings/config.h"
#include "shared/checks.h"
#include "test_settings.h"

namespace
{
	using namespace made_up_game;

	constexpr int kLive = LifeScene::kLive;
	constexpr int kShared = LifeScene::kShared;
	constexpr double kStep = face::kStepSeconds;
	constexpr double kOutOfShape = 7;  // of what an eye reader says

	void IgnoreCracklesOfGame(LifeScene& scene)
	{
		PlayingSound* crackle = nullptr;
		const int slips = scene.CountSlips(0.75, kShared, [&] {
			crackle = scene.game.audio.Start(CracklePath(3), VoiceState::kHeard);
			scene.game.audio.SetSource(*crackle, scene.robots[kShared].bone);
		});
		scene.EndVoice(crackle);
		Check(slips <= 1 && !scene.CountCrackles(),
		      "the game's own crackle: the picture doesn't slip any more because of that");
	}

	void SlipByChance(LifeScene& scene)
	{
		scene.game.audio.requested.clear();
		g_config.screenGlitches = true;
		g_config.glitchFrom = 2;
		g_config.glitchTo = 2;
		PlayingSound* voice = scene.Say(scene.voices.anotherLine, kLive);
		const int shared = scene.CountSlips(5, kShared);
		const int live = scene.CountSlips(3, kLive);
		scene.EndVoice(voice);
		Tell("a random glitch every 2 s: %d slipping pictures of one robot in 5 s, %d of the live one in 3 s, %d "
		     "crackles from all",
		     shared, live, scene.CountCrackles());
		Check(shared >= 4 && live >= 2 && scene.CountCrackles() >= 8,
		      "random glitches: their pictures slip, drawn live or not, with the sound");
		UseUsualSettings();
		g_config.*scene.kind.areOthersOn = false;
		g_config.screenGlitches = false;
		scene.Run(1.2);
	}

	// Takes so much of a robot's life, and says which eyes it has in the next 0.3 s.
	EyesSeen Hit(LifeScene& scene, int robot, float share)
	{
		scene.HealthOf(robot) -= share;
		EyesSeen eyes;
		for (int i = 0; i < 5; ++i)
		{
			scene.Run(0.06);
			eyes.Count(scene.EyesOf(robot));
		}
		return eyes;
	}

	int CountShut(const EyesSeen& eyes)
	{
		return eyes.Of({kEyesInPain, face::kEyesShut, face::kEyesHalf});
	}

	void FlinchAtLightHits(LifeScene& scene)
	{
		scene.game.audio.requested.clear();
		scene.Run(0.3);
		const EyesSeen live = Hit(scene, kLive, 0.05f);
		scene.Run(0.7);
		const EyesSeen shared = Hit(scene, kShared, 0.05f);
		live.Tell("hit, live");
		shared.Tell("hit, shared");
		Check(CountShut(live) >= 2 && CountShut(shared) >= 2 && !scene.CountCrackles(),
		      "hit: they squeeze their eyes shut, without a glitch");
		scene.Run(0.8);
		const EyesSeen later = scene.WatchEyes(1, kLive);
		later.Tell("a second later");
		Check(CountShut(later) <= 7, "and open them again");  // he may blink, even twice, or glance somewhere
		Hit(scene, kLive, 0.17f);
		scene.Run(1.5);
		Check(!scene.CountCrackles(), "17 % of his life at once: not enough for a glitch");
	}

	bool AreClearlyOpen(int eyes)
	{
		return eyes == face::kEyesOpen || eyes == face::kEyesStern || eyes == face::kEyesLeft ||
		       eyes == face::kEyesRight || (eyes >= face::kEyesHalfLeft && eyes <= face::kEyesFarRight);
	}

	// What was seen of a robot while its picture slipped because of a heavy hit.
	struct HeavyHit
	{
		int pictures = 0;
		int slipping = 0;
		int inPain = 0;  // it shows in his face
		int open = 0;    // his eyes are open, as if nothing had happened
	};

	HeavyHit HitLiveOneHard(LifeScene& scene)
	{
		constexpr int kPictures = 8;       // as long as the glitch lasts
		constexpr int kUnreadable = 3;     // at first the bands slip so far, and his head too, that nothing can be told
		constexpr double kClear = 6;
		HeavyHit hit;
		std::string eyesSeen;
		scene.HealthOf(kLive) -= 0.2f;
		scene.SearchFurther(9);
		for (int i = 0; i < kPictures; ++i)
		{
			scene.Run(kStep);
			const int eyes = scene.EyesOf(kLive);
			++hit.pictures;
			hit.slipping += scene.Unlikeness() > kOutOfShape;
			hit.inPain += i >= kUnreadable && AreShutOrBlink(eyes);
			hit.open += scene.Unlikeness() < kClear && AreClearlyOpen(eyes);
			eyesSeen += " " + std::to_string(eyes);
		}
		scene.SearchFurther(0);
		Tell("his eyes during the glitch:%s; clearly open: %d", eyesSeen.c_str(), hit.open);
		return hit;
	}

	HeavyHit HitSharedOneHard(LifeScene& scene)
	{
		HeavyHit hit;
		scene.HealthOf(kShared) -= 0.2f;
		const IDirect3DTexture9* usual = scene.Shown(kShared);
		for (int i = 0; i < 7; ++i)
		{
			scene.Run(kStep);
			++hit.pictures;
			if (scene.Shown(kShared) == usual || !scene.HasMomentaryDrawing(kShared))
				continue;
			++hit.slipping;
			hit.inPain += scene.ShowsHardHit(kShared);
		}
		return hit;
	}

	void SlipAtHeavyHits(LifeScene& scene)
	{
		scene.SetFighting({kLive, kShared}, true);
		scene.Run(2.2);
		const HeavyHit live = HitLiveOneHard(scene);
		const int cracklesOfFirst = scene.CountCrackles();
		scene.Run(1);
		const bool isOver = scene.EyesOf(kLive) != kEyesInPain;
		const HeavyHit shared = HitSharedOneHard(scene);
		Tell("20 %% at once: %d of %d pictures slip (live), from the 4th on he is in pain in %d; %d of %d (shared), in "
		     "pain in %d; %d and then %d crackles",
		     live.slipping, live.pictures, live.inPain, shared.slipping, shared.pictures, shared.inPain,
		     cracklesOfFirst, scene.CountCrackles());
		Check(live.slipping >= 2 && live.pictures >= 5 && shared.slipping >= 4 && cracklesOfFirst == 1 &&
		          scene.CountCrackles() == 2 && scene.RednessOf(kLive) > 2,
		      "20 % at once, in a fight: the picture slips badly, with a loud crackle");
		Check(live.inPain >= live.pictures - 4 && !live.open && shared.inPain == shared.slipping && isOver,
		      "and his face shows the hit as long as the glitch lasts, also when he isn't drawn live");
	}

	void SlipWithLittleLife(LifeScene& scene)
	{
		scene.Run(1);
		scene.HealthOf(kLive) = 0.12f;
		scene.Run(1.2);
		const int slips = scene.CountSlips(6, kLive);
		Tell("with 12 %% of his life: %d of 75 pictures slip", slips);
		Check(slips >= 4 && slips < 50, "badly damaged: his picture fails again and again");
		scene.SetFighting({kLive, kShared}, false);
		scene.HealthOf(kLive) = 0.8f;
		scene.HealthOf(kShared) = 0.8f;
		scene.Run(4.4);
	}
}

void TestDamage(LifeScene& scene)
{
	IgnoreCracklesOfGame(scene);
	SlipByChance(scene);
	FlinchAtLightHits(scene);
	SlipAtHeavyHits(scene);
	SlipWithLittleLife(scene);
}

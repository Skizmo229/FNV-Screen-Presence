// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The settings of what happens when something hits a robot: how badly and how long the picture slips, how loud it
// crackles, how heavy a hit has to be, whether it flinches, and when little life is left.
#include "effects_test.h"

#include "faces/face_limits.h"
#include "settings/config.h"
#include "shared/checks.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
	constexpr int kLive = LifeScene::kLive;
	constexpr int kShared = LifeScene::kShared;
	constexpr double kStep = face::kStepSeconds;
	constexpr float kHeavy = 0.3f;  // a share of its life that is a heavy hit, usually
	constexpr float kLight = 0.05f;

	// Pictures that are out of shape, and how much they differ from the usual one, on average.
	struct Slips
	{
		int count = 0;
		double difference = 0;

		void Add(const Slips& more)
		{
			const int all = count + more.count;
			difference = (difference * count + more.difference * more.count) / (std::max)(all, 1);
			count = all;
		}
	};

	// The same for a robot that is drawn live and one that isn't.
	struct BothSlips
	{
		Slips live;
		Slips shared;
	};

	class HitSettingsTest
	{
	public:
		explicit HitSettingsTest(LifeScene& scene) : scene_(scene)
		{
			scene_.LookAt(kLive);
			usualLive_ = scene_.seen;
			scene_.LookAt(kShared);
			usualShared_ = scene_.seen;
		}

		void Run()
		{
			TestStrength();
			TestLength();
			TestVolume();
			TestHeaviness();
			TestFlinch();
			TestLowHealth();
		}

	private:
		void TestStrength();
		void TestLength();
		void TestVolume();
		void TestHeaviness();
		void TestFlinch();
		void TestLowHealth();

		Slips LookForSlip(int robot, const Picture& usual);
		BothSlips Hit(float share, double seconds);
		BothSlips HitThreeTimes();
		std::pair<int, int> CountShutEyes(float share);
		int CountFailures(double seconds);
		void CalmDown() { scene_.Run(2.2); }

		LifeScene& scene_;
		Picture usualLive_;
		Picture usualShared_;
		BothSlips usual_;  // three heavy hits with the usual settings
	};

	// After the next 0.08 s: one slipping picture, or none.
	Slips HitSettingsTest::LookForSlip(int robot, const Picture& usual)
	{
		constexpr double kQuiteDifferent = 3;
		scene_.Run(kStep);
		scene_.LookAt(robot);
		const double difference = Difference(scene_.seen, usual, kRed);
		return difference > kQuiteDifferent ? Slips{1, difference} : Slips{};
	}

	// Hits both of them, and heals them in the end.
	BothSlips HitSettingsTest::Hit(float share, double seconds)
	{
		scene_.game.audio.requested.clear();
		scene_.HealthOf(kLive) -= share;
		scene_.HealthOf(kShared) -= share;
		BothSlips slips;
		for (double passed = 0; passed < seconds; passed += 2 * kStep)
		{
			slips.live.Add(LookForSlip(kLive, usualLive_));
			slips.shared.Add(LookForSlip(kShared, usualShared_));
		}
		scene_.HealthOf(kLive) = 1;
		scene_.HealthOf(kShared) = 1;
		return slips;
	}

	// One hit is only a few pictures, and each slips as far as chance has it.
	BothSlips HitSettingsTest::HitThreeTimes()
	{
		BothSlips all = Hit(kHeavy, 1.4);
		for (int i = 0; i < 2; ++i)
		{
			CalmDown();
			const BothSlips one = Hit(kHeavy, 1.4);
			all.live.Add(one.live);
			all.shared.Add(one.shared);
		}
		return all;
	}

	void HitSettingsTest::TestStrength()
	{
		usual_ = HitThreeTimes();
		Tell("three heavy hits: %d and %d of 27 pictures slip, by %.1f and %.1f", usual_.live.count,
		     usual_.shared.count, usual_.live.difference, usual_.shared.difference);
		Check(usual_.live.count >= 9 && usual_.shared.count >= 9 && scene_.CountCrackles() == 2,
		      "a heavy hit as it comes: the picture slips, with a crackle");
		CalmDown();
		g_config.glitchStrength = 30;
		ApplySetting(scene_, L"ScreenGlitchStrength");
		const BothSlips weak = HitThreeTimes();
		CalmDown();
		g_config.glitchStrength = 200;
		ApplySetting(scene_, L"ScreenGlitchStrength");
		const BothSlips strong = HitThreeTimes();
		Tell("strength 30 %%: by %.1f and %.1f; 200 %%: %.1f and %.1f", weak.live.difference, weak.shared.difference,
		     strong.live.difference, strong.shared.difference);
		Check(strong.live.difference > 1.4 * weak.live.difference &&
		          strong.shared.difference > 1.4 * weak.shared.difference,
		      "ScreenGlitchStrength: little or a lot, drawn live or not");
		g_config.glitchStrength = 100;
		ApplySetting(scene_, L"ScreenGlitchStrength");
	}

	void HitSettingsTest::TestLength()
	{
		g_config.glitchLength = 300;
		const BothSlips longer = Hit(kHeavy, 2.8);
		Tell("length 300 %%: %d and %d pictures", longer.live.count, longer.shared.count);
		Check(longer.live.count >= usual_.live.count / 3 + 4 && longer.shared.count >= usual_.shared.count / 3 + 4,
		      "ScreenGlitchLength: it takes longer");
		g_config.glitchLength = 100;
		CalmDown();
	}

	void HitSettingsTest::TestVolume()
	{
		constexpr double kQuieterAtHalf = 13;  // decibels than the file: the crackle of a hit is 7 dB quieter anyway
		g_config.crackleVolume = 0;
		const BothSlips silent = Hit(kHeavy, 1.4);
		const int crackles = scene_.CountCrackles();
		CalmDown();
		g_config.crackleVolume = 50;
		Hit(kHeavy, 1.4);
		const auto& requested = scene_.game.audio.requested;
		const double quieter = requested.empty() ? 0 : requested.back().quieterDecibels;
		Tell("crackles with volume 0: %d; with 50 %%: %.1f dB quieter than the file", crackles, quieter);
		Check(!crackles && silent.live.count >= 3 && fabs(quieter - kQuieterAtHalf) < 0.2,
		      "CrackleVolume: silent, though the picture slips; half as loud is 6 dB less");
		g_config.crackleVolume = 100;
		CalmDown();
	}

	void HitSettingsTest::TestHeaviness()
	{
		// what still differs then is the head that jerks, and the soldier's chin straps that swing
		constexpr double kNoSlip = 0.85;
		g_config.heavyHitPercent = 50;
		const BothSlips less = Hit(kHeavy, 1.4);
		Check(!less.live.count || less.live.difference < kNoSlip * usual_.live.difference,
		      "HeavyHitPercent=50: 30 % at once isn't a heavy hit any more");
		Check(!scene_.CountCrackles(), "so nothing crackles");
		CalmDown();
		g_config.heavyHitPercent = 20;
		g_config.heavyHits = false;
		Hit(kHeavy, 1.4);
		Check(!scene_.CountCrackles(), "HeavyHits=0: no glitch at all");
		CalmDown();
	}

	// How often the eyes of each are shut after a hit, in four drawings.
	std::pair<int, int> HitSettingsTest::CountShutEyes(float share)
	{
		scene_.HealthOf(kLive) -= share;
		scene_.HealthOf(kShared) -= share;
		int live = 0;
		int shared = 0;
		for (int i = 0; i < 4; ++i)
		{
			scene_.Run(kStep);
			live += AreShut(scene_.EyesOf(kLive));
			shared += AreShut(scene_.EyesOf(kShared));
		}
		scene_.HealthOf(kLive) = 1;
		scene_.HealthOf(kShared) = 1;
		return {live, shared};
	}

	void HitSettingsTest::TestFlinch()
	{
		const auto [live, shared] = CountShutEyes(kLight);
		CalmDown();
		g_config.hitFlinch = false;
		const auto [braveLive, braveShared] = CountShutEyes(kLight);
		Tell("eyes shut after a hit: %d and %d of 4; with HitFlinch=0 %d and %d", live, shared, braveLive, braveShared);
		Check(live >= 2 && shared >= 2 && braveLive <= 1 && braveShared <= 1, "HitFlinch=0: they don't flinch");
		g_config.hitFlinch = true;
		g_config.heavyHits = true;
		CalmDown();
	}

	// In how many pictures it looks quite different from just before: it moves a little by itself all the time.
	int HitSettingsTest::CountFailures(double seconds)
	{
		constexpr double kFailure = 5;
		int failures = 0;
		for (double passed = 0; passed < seconds; passed += kStep)
		{
			scene_.LookAt(kLive);
			const Picture before = scene_.seen;
			failures += LookForSlip(kLive, before).difference > kFailure;
		}
		return failures;
	}

	void HitSettingsTest::TestLowHealth()
	{
		g_config.lowHealth = false;
		scene_.HealthOf(kLive) = 0.12f;
		scene_.Run(1.2);
		const int off = CountFailures(4);
		g_config.lowHealth = true;
		g_config.lowHealthPercent = 60;
		scene_.HealthOf(kLive) = 0.5f;
		scene_.Run(1.2);
		const int on = CountFailures(9);
		scene_.HealthOf(kLive) = 1;
		Tell("LowHealth=0 with 12 %% left: %d of 50 pictures slip; LowHealthPercent=60 with 50 %% left: %d of 112",
		     off, on);
		Check(off <= 5 && on >= 3 && on > off, "LowHealth and LowHealthPercent: never, or already with half his life");
		CalmDown();
	}
}

void TestHitSettings(LifeScene& scene)
{
	HitSettingsTest(scene).Run();
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See screen_damage_test.h. A made-up xNVSE tells the plugin whom a magic effect hits.
#include "screen_damage_test.h"

#include "engine/game_data.h"
#include "engine/pulse_hits.h"
#include "life_scene.h"
#include "plugin_insides.h"
#include "settings/config.h"
#include "shared/checks.h"
#include "test_settings.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <set>

namespace
{
	using namespace made_up_game;

	constexpr int kLive = LifeScene::kLive;
	constexpr int kShared = LifeScene::kShared;
	constexpr int kWhole = 5;         // nothing happens to this one
	constexpr double kStep = face::kStepSeconds;

	// The part of xNVSE that tells plugins about events.
	NVSEEventManagerInterface::NativeEventHandler g_handler = nullptr;

	bool SetHandler(const char* event, NVSEEventManagerInterface::NativeEventHandler handler)
	{
		if (_stricmp(event, "onmagiceffecthit"))
			return false;
		g_handler = handler;
		return true;
	}

	void* QueryInterface(UInt32 id)
	{
		static NVSEEventManagerInterface events = {nullptr, nullptr, nullptr, SetHandler, nullptr};
		return id == kInterface_EventManager ? &events : nullptr;
	}

	class ScreenDamageTest
	{
	public:
		ScreenDamageTest(LifeScene& scene) : scene_(scene)
		{
			pulse_.At<uint32_t>(engine::kForm_Id) = engine::kPulseEffects[0];
			otherPulse_.At<uint32_t>(engine::kForm_Id) = engine::kPulseEffects[1];
			fire_.At<uint32_t>(engine::kForm_Id) = 0x00012345;
			NVSEInterface nvse = {};
			nvse.QueryInterface = QueryInterface;
			engine::FindEvents(nvse);
			AnnounceDataLoaded();
		}

		void Run()
		{
			TestFirstCracks();
			TestWorse();
			TestAllPatterns();
			TestAfterLoading();
			TestDead();
			TestRepaired();
			TestRepairsItself();
			TestCracksOff();
			TestPulse();
			TestPulseOnCracks();
			TestPulseAgain();
			TestPulseKills();
			TestPulseOff();
		}

	private:
		// ---- cracks
		void TestFirstCracks();
		void TestWorse();
		void TestAllPatterns();
		void TestAfterLoading();
		void TestDead();
		void TestRepaired();
		void TestRepairsItself();
		void TestCracksOff();

		// ---- pulses
		void TestPulse();
		void TestPulseOnCracks();
		void TestPulseAgain();
		void TestPulseKills();
		void TestPulseOff();

		uint32_t IdOf(int robot) const { return scene_.robots[robot].actor.Id(); }
		float& ScreenOf(int robot) { return scene_.robots[robot].actor.screen; }
		crt_glass::CrackLook CracksOf(int robot) const { return insides::CracksOf(IdOf(robot)); }

		void Hit(int robot, GameObject& effect)
		{
			void* parameters[] = {&scene_.robots[robot].actor, &effect};
			g_handler(nullptr, parameters);
		}

		bool ShowsSnow(int robot) const { return insides::IsSnowOrDarkGlass(scene_.Shown(robot)); }

		// How much of a robot's picture differs from that of a whole one with the same drawing: that is what its cracks
		// do. Looks for the most alike pictures for a while, because both blink and look around.
		double Damage(int robot);

		// How long only snow is seen, and how often the face comes through meanwhile.
		struct SnowSeen
		{
			double seconds = 0;
			int glimpses = 0;
			bool isAtOnce = false;
		};
		SnowSeen WatchSnow(int robot, double seconds);

		LifeScene& scene_;
		GameObject pulse_;
		GameObject otherPulse_;
		GameObject fire_;
	};

	double ScreenDamageTest::Damage(int robot)
	{
		double least = 255;
		for (int i = 0; i < 40; ++i)
		{
			scene_.Run(kStep);
			if (!scene_.LookAt(kWhole))
				continue;
			const Picture whole = scene_.seen;
			if (scene_.LookAt(robot))
				least = (std::min)(least, Difference(scene_.seen, whole, kRed));
		}
		return least;
	}

	void ScreenDamageTest::TestFirstCracks()
	{
		const double before = Damage(kShared);
		scene_.game.audio.requested.clear();
		ScreenOf(kLive) = ScreenOf(kShared) = 0.9f;
		scene_.Run(0.5);
		Check(CracksOf(kLive).stage == crt_glass::kWholeGlass && !scene_.CountCrackles(),
		      "a scratch isn't a crack: the glass is whole with 90 % of the screen left");
		ScreenOf(kLive) = ScreenOf(kShared) = 0.7f;
		scene_.Run(0.5);
		const double after = Damage(kShared);
		Tell("a shared picture differs by %.2f from that of a whole robot, before %.2f; crackles %d", after, before,
		     scene_.CountCrackles());
		Check(CracksOf(kLive).stage == crt_glass::kFirstCracks && CracksOf(kShared).stage == crt_glass::kFirstCracks &&
		          after > before + 0.3,
		      "a hit on the screen: the glass cracks, drawn live or not");
		Check(scene_.CountCrackles() == 2 && CracksOf(kWhole).stage == crt_glass::kWholeGlass,
		      "with a crackle each, and no other robot has cracks");
		Check(scene_.IsDrawnLive(kLive) && scene_.HasFinishedDrawing(kShared) &&
		          scene_.Shown(kShared) != scene_.Shown(kWhole),
		      "who isn't drawn live has a texture of its own now");
	}

	void ScreenDamageTest::TestWorse()
	{
		const crt_glass::CrackLook before = CracksOf(kShared);
		const double few = Damage(kShared);
		ScreenOf(kShared) = 0.3f;
		scene_.Run(0.5);
		const double many = Damage(kShared);
		const int manyStage = CracksOf(kShared).stage;
		scene_.game.audio.requested.clear();
		scene_.Run(20);
		const int whileCracked = scene_.CountCrackles();
		ScreenOf(kShared) = 0;
		scene_.Run(0.5);
		const double shattered = Damage(kShared);
		Tell("differs by %.2f, then %.2f, then %.2f", few, many, shattered);
		Check(manyStage == crt_glass::kManyCracks && CracksOf(kShared).stage == crt_glass::kShattered &&
		          CracksOf(kShared).pattern == before.pattern && few < many && many < shattered,
		      "more hits: more cracks, and the old ones stay");
		scene_.game.audio.requested.clear();
		int seconds = 0;
		for (; seconds < 90 && scene_.CountCrackles() < 2; ++seconds)  // four in ten failures are heard
			scene_.Run(1);
		Tell("crackles: %d in 20 s with many cracks, %d in %d s now", whileCracked, scene_.CountCrackles(), seconds);
		Check(whileCracked == 0 && scene_.CountCrackles() >= 2, "a shattered screen fails again and again");
	}

	void ScreenDamageTest::TestAllPatterns()
	{
		std::set<int> patterns;
		for (int robot = 0; robot < crt_glass::kCrackPatterns; ++robot)
			if (robot != kWhole)
				ScreenOf(robot) = 0.4f;
		scene_.Run(1);
		for (int robot = 0; robot < crt_glass::kCrackPatterns; ++robot)
			if (robot != kWhole)
				patterns.insert(CracksOf(robot).pattern);
		std::set<IDirect3DTexture9*> textures;
		for (int robot = 0; robot < crt_glass::kCrackPatterns; ++robot)
			textures.insert(scene_.Shown(robot));
		Tell("%zu patterns and %zu textures on %d robots, one of them whole", patterns.size(), textures.size(),
		     crt_glass::kCrackPatterns);
		Check(patterns.size() == crt_glass::kCrackPatterns - 1 && textures.size() == crt_glass::kCrackPatterns,
		      "seven robots with broken screens: no two have the same cracks");
	}

	void ScreenDamageTest::TestAfterLoading()
	{
		const crt_glass::CrackLook before = CracksOf(kShared);
		const crt_glass::CrackLook other = CracksOf(kLive);
		Check(before.stage == crt_glass::kShattered, "a part of it repaired: as shattered as before");
		AnnounceLoading();
		Check(scene_.AllShowGamePicture(), "loading a save: all have the game's picture");
		scene_.Run(3);
		Check(CracksOf(kLive) == other && CracksOf(kShared).pattern == before.pattern &&
		          CracksOf(kShared).stage == crt_glass::kManyCracks && scene_.HasFinishedDrawing(kShared) &&
		          Damage(kShared) > 0.5,
		      "and then cracks in the same way as before, as many as this save says");
	}

	void ScreenDamageTest::TestDead()
	{
		scene_.SetLifeState(kShared, LifeState::kDead);
		scene_.SetLifeState(kWhole, LifeState::kDead);
		scene_.Run(4);
		const bool isPlain = ShowsSnow(kWhole);
		const bool isCracked = !ShowsSnow(kShared) && scene_.Shown(kShared) != scene_.Shown(kWhole);
		const double darkness = scene_.BrightnessOf(kShared);
		scene_.LookAt(kWhole);
		const Picture dark = scene_.seen;
		scene_.LookAt(kShared);
		const double differs = Difference(scene_.seen, dark, kRed);
		Tell("the dark glass is %.1f bright, and differs by %.2f from a whole one", darkness, differs);
		Check(isPlain && isCracked && darkness < 15 && differs > 0.1,
		      "a dead one's screen is dark, and still has its cracks");
		scene_.SetLifeState(kShared, LifeState::kAlive);
		scene_.SetLifeState(kWhole, LifeState::kAlive);
		scene_.Run(3);
	}

	void ScreenDamageTest::TestRepaired()
	{
		for (int robot = 0; robot < LifeScene::kRobots; ++robot)
			ScreenOf(robot) = 1;
		scene_.Run(0.5);
		const double after = Damage(kShared);
		Tell("differs by %.2f", after);
		Check(CracksOf(kShared).stage == crt_glass::kWholeGlass && CracksOf(kLive).stage == crt_glass::kWholeGlass &&
		          after < 0.3,
		      "repaired: the glass is whole again");
	}

	// As the army's soldiers do in the game: 2 % in a second.
	void ScreenDamageTest::TestRepairsItself()
	{
		ScreenOf(kShared) = 0;
		scene_.Run(0.5);
		std::set<int> stages;
		double whole = 0;
		for (int percent = 0; percent <= 100; percent += 2)
		{
			ScreenOf(kShared) = percent / 100.0f;
			scene_.Run(0.2);
			stages.insert(CracksOf(kShared).stage);
			if (!whole && CracksOf(kShared).stage == crt_glass::kWholeGlass)
				whole = percent;
		}
		Tell("whole again with %.0f %% of it left", whole);
		Check(stages == std::set<int>{crt_glass::kWholeGlass, crt_glass::kShattered} && whole > 80 && whole < 95,
		      "one that repairs itself: the glass doesn't grow together crack by crack, it is whole at the end");
	}

	void ScreenDamageTest::TestCracksOff()
	{
		ScreenOf(kLive) = ScreenOf(kShared) = 0.2f;
		scene_.Run(0.5);
		const crt_glass::CrackLook before = CracksOf(kShared);
		g_config.crackedGlass = false;
		scene_.Run(0.5);
		const double off = Damage(kShared);
		Check(CracksOf(kShared).stage == crt_glass::kWholeGlass && off < 0.3, "CrackedGlass=0: no cracks");
		g_config.crackedGlass = true;
		scene_.Run(0.5);
		Check(before.stage != crt_glass::kWholeGlass && CracksOf(kShared) == before, "and with 1 the same ones again");
		ScreenOf(kLive) = ScreenOf(kShared) = 1;
		scene_.Run(1);
	}

	// ---------------------------------------------------------------- pulses

	ScreenDamageTest::SnowSeen ScreenDamageTest::WatchSnow(int robot, double seconds)
	{
		SnowSeen seen;
		bool wasSnow = false;
		scene_.Run(Frames::kSeconds);
		seen.isAtOnce = ShowsSnow(robot);
		double lastSnow = 0;
		for (double passed = Frames::kSeconds; passed < seconds; passed += Frames::kSeconds)
		{
			const bool isSnow = ShowsSnow(robot);
			if (isSnow)
				lastSnow = passed;
			seen.glimpses += wasSnow && !isSnow;
			wasSnow = isSnow;
			scene_.Run(Frames::kSeconds);
		}
		seen.seconds = lastSnow;
		return seen;
	}

	void ScreenDamageTest::TestPulse()
	{
		Check(g_handler != nullptr, "the plugin asks xNVSE for the hits of magic effects");
		if (!g_handler)
			return;
		Hit(kShared, fire_);
		scene_.Run(0.1);
		Check(!ShowsSnow(kShared), "another magic effect: nothing");
		const NiObject* const texture = scene_.TextureOf(kShared);
		const uint32_t holders = texture->At<uint32_t>(engine::kNiObject_References);
		scene_.game.audio.requested.clear();
		Hit(kLive, pulse_);
		Hit(kShared, otherPulse_);
		Hit(kShared, pulse_);
		const SnowSeen seen = WatchSnow(kShared, 3);
		Tell("snow at once: %d, for %.2f s, the face comes through %d times; crackles %d", seen.isAtOnce, seen.seconds,
		     seen.glimpses, scene_.CountCrackles());
		Check(seen.isAtOnce && seen.seconds > 1.7 && seen.seconds < 2.1 && seen.glimpses == 4,
		      "a pulse: snow for about two seconds, in which the face comes through three times");
		Check(scene_.CountCrackles() == 2, "with a crackle each");
		Check(scene_.TextureOf(kShared) == texture &&
		          texture->At<uint32_t>(engine::kNiObject_References) == holders && scene_.IsDrawnLive(kLive) &&
		          !ShowsSnow(kWhole),
		      "then everything is as before, and nobody else has noticed anything");
		Hit(kLive, pulse_);
		const SnowSeen live = WatchSnow(kLive, 3);
		Check(live.isAtOnce && live.glimpses == 4 && live.seconds < 2.1, "the same for one that is drawn live");
	}

	void ScreenDamageTest::TestPulseOnCracks()
	{
		ScreenOf(kShared) = 0.1f;
		scene_.Run(1);
		Hit(kShared, pulse_);
		scene_.Run(0.3);
		const bool isPlainSnow = ShowsSnow(kShared);
		const bool isCracked = scene_.Shown(kShared) != nullptr && !isPlainSnow && scene_.HasFinishedDrawing(kShared);
		Check(isCracked, "it snows behind broken glass as well");
		scene_.Run(3);
		ScreenOf(kShared) = 1;
		scene_.Run(3);
		Check(scene_.HasFinishedDrawing(kShared) || scene_.HasMomentaryDrawing(kShared), "and that ends, too");
	}

	void ScreenDamageTest::TestPulseAgain()
	{
		scene_.game.audio.requested.clear();
		Hit(kShared, pulse_);
		WatchSnow(kShared, 1);
		Hit(kShared, pulse_);
		const SnowSeen seen = WatchSnow(kShared, 3);
		Tell("after the second hit: %.2f s, %d times; crackles %d", seen.seconds, seen.glimpses, scene_.CountCrackles());
		Check(seen.isAtOnce && seen.seconds > 1.7 && seen.seconds < 2.1, "another hit meanwhile: all of it anew");
	}

	void ScreenDamageTest::TestPulseKills()
	{
		Hit(kShared, pulse_);
		scene_.HealthOf(kShared) = 0;
		scene_.SetLifeState(kShared, LifeState::kDying);
		scene_.Run(0.1);
		const bool snows = ShowsSnow(kShared);
		scene_.Run(0.5);
		scene_.LookAt(kShared);
		const bool hasFace = !ShowsSnow(kShared);
		scene_.SetLifeState(kShared, LifeState::kDead);
		scene_.Run(2);
		Check(snows && hasFace && ShowsSnow(kShared) && scene_.BrightnessOf(kShared) < 15,
		      "killed by it: snow for a moment, then its screen goes off as always");
		scene_.HealthOf(kShared) = 1;
		scene_.SetLifeState(kShared, LifeState::kAlive);
		scene_.Run(3);
	}

	void ScreenDamageTest::TestPulseOff()
	{
		g_config.pulseScramble = false;
		Hit(kShared, pulse_);
		scene_.Run(0.1);
		const bool isOff = !ShowsSnow(kShared);
		g_config.pulseScramble = true;
		scene_.Run(0.1);
		Check(isOff && !ShowsSnow(kShared), "PulseScramble=0: no snow, and none later");
		g_config.pulseSeconds = 4;
		Hit(kShared, pulse_);
		const SnowSeen seen = WatchSnow(kShared, 5);
		Tell("PulseSeconds=4: %.2f s", seen.seconds);
		Check(seen.seconds > 3.5 && seen.seconds < 4.1, "PulseSeconds: it takes as long as that says");
		g_config.pulseSeconds = 2;
	}
}

void TestScreenDamage(const RobotKind& kind, const Voices& voices)
{
	const auto scene = std::make_unique<LifeScene>(kind, voices);  // too large for the stack
	const uint32_t holders = scene->picture.Holders();
	scene->StandInFrontOfFirst(0, 300);
	UseUsualSettings();
	g_config.screenGlitches = false;
	g_config.eyesFollow = false;
	g_config.*kind.areOthersOn = false;
	const auto test = std::make_unique<ScreenDamageTest>(*scene);
	scene->Run(3);
	test->Run();
	made_up_game::AnnounceLoading();
	Tell("the game's picture is held %u times (%u before)", scene->picture.Holders(), holders);
	Check(scene->AllShowGamePicture() && scene->picture.Holders() == holders,
	      "loading a save: everything is as it was");
	scene->frames.TellDurations();
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See death_screen_test.h. Only this part of the plugin runs, 60 times a second, and the animations of four robots.
#include "death_screen_test.h"

#include "engine/controller_stand_in.h"
#include "engine/game_data.h"
#include "made_up_game/game.h"
#include "made_up_game/made_up_time.h"
#include "made_up_game/robot.h"
#include "plugin_insides.h"
#include "settings/config.h"
#include "shared/checks.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <iterator>

namespace
{
	using namespace made_up_game;

	constexpr double kFrameSeconds = 1 / 60.0;
	constexpr float kUsualForward = engine::kRobotGlassPlace.y;  // of the glass, seen from the bone above it

	// The death animation of a Securitron, every 0.033 s: how far in front its glass is, and how much it shines.
	// Measured in the game's file mtdeath.kf.
	constexpr double kSecondsPerKey = 0.033;
	constexpr float kForwardInDeath[] = {
		20.583f, 12.463f, 7.832f, 5.96f, 6.119f, 7.579f, 9.61f, 11.483f, 12.468f, 11.836f, 8.857f,
	};
	constexpr float kLightInDeath[] = {0.835f, 0.802f, 0.723f, 0.609f, 0.475f, 0.335f, 0.201f, 0.087f, 0.007f, 0, 0};

	// A robot with everything that the animations change on its glass.
	struct DyingRobot
	{
		DyingRobot(uint32_t id, GameObject& room, BoneAnimation::Way way) :
			robot(id, room), moves(robot.root, robot.bone, robot.holder, way)
		{
			robot.glass.SetMaterial(&robot.material);
			float* place = &robot.bone.At<float>(engine::kNiAVObject_LocalPosition);
			place[0] = engine::kRobotGlassPlace.x;
			place[1] = engine::kRobotGlassPlace.y;
			place[2] = engine::kRobotGlassPlace.z;
			robot.bone.At<float>(engine::kNiAVObject_LocalScale) = engine::kRobotGlassPlace.scale;
		}

		uint32_t Id() const { return robot.actor.Id(); }

		// Where the real glass is.
		float Forward() const { return robot.bone.At<float>(engine::kNiAVObject_LocalPosition + sizeof(float)); }

		// The game's animations have everything as they made it, and nobody else holds anything.
		bool IsUntouched()
		{
			return moves.IsUntouched() && robot.light.IsUntouched() && robot.bone.Holders() == 1 &&
			       robot.material.Holders() == 1;
		}

		// What the game does in every frame, after the plugin: the usual animation holds the glass at its place, the
		// one for death takes it away.
		void Animate()
		{
			if (diedAt < 0)
			{
				moves.Write(kUsualForward);
				robot.light.Write(engine::kRobotGlassLight);
				return;
			}
			const size_t key = static_cast<size_t>((TimeNow() - diedAt) / kSecondsPerKey);
			const size_t last = std::size(kForwardInDeath) - 1;
			moves.Write(kForwardInDeath[(std::min)(key, last)]);
			robot.light.Write(kLightInDeath[(std::min)(key, last)]);
		}

		Robot robot;
		BoneAnimation moves;
		double diedAt = -1;  // negative: alive
	};

	// What was seen of a glass during some time.
	struct GlassSeen
	{
		float nearest = 99;
		float farthest = 0;
		float brightest = 0;
		float darkest = 99;

		bool IsInPlace() const { return nearest > kUsualForward - 0.1f && farthest < kUsualForward + 0.1f; }
		bool IsUsual() const { return IsInPlace() && brightest < 0.05f && darkest > 0.03f; }
	};

	class DeathScreenTest
	{
	public:
		DeathScreenTest();
		void Run();

	private:
		void WatchWithoutHelp();
		void KeepGlass();
		void ComeToLife();
		void NoticeTooLate();
		void UnloadRobot();
		void KeepWhatIsThere();
		void SwitchOff();

		GlassSeen Watch(double seconds, const DyingRobot& robot);
		void LetDie(DyingRobot& robot);
		void Keep(DyingRobot& robot);

		static constexpr BoneAnimation::Way kFromTheRoot = BoneAnimation::Way::kFromTheRoot;

		Game game_;
		std::deque<DyingRobot> robots_;
	};

	DeathScreenTest::DeathScreenTest()
	{
		constexpr uint32_t kFirstId = 0x00155DC1;
		robots_.emplace_back(kFirstId, game_.room, kFromTheRoot);
		robots_.emplace_back(kFirstId + 1, game_.room, kFromTheRoot);
		robots_.emplace_back(kFirstId + 2, game_.room, kFromTheRoot);
		robots_.emplace_back(kFirstId + 3, game_.room, BoneAnimation::Way::kOnTheBone);
		robots_[2].robot.bone.SetName("Bip01 Something");  // it has no such bone
		robots_[3].robot.glass.SetMaterial(nullptr);       // and this one no material
		for (DyingRobot& robot : robots_)
			game_.Add(robot.robot.actor);
	}

	void DeathScreenTest::Run()
	{
		g_config.deathScreen = true;
		WatchWithoutHelp();
		KeepGlass();
		ComeToLife();
		NoticeTooLate();
		UnloadRobot();
		KeepWhatIsThere();
		SwitchOff();
	}

	GlassSeen DeathScreenTest::Watch(double seconds, const DyingRobot& robot)
	{
		GlassSeen seen;
		for (int left = static_cast<int>(ceil(seconds / kFrameSeconds - 1e-6)); left > 0; --left)
		{
			g_deathScreen.Frame(TimeNow());
			for (DyingRobot& one : robots_)
				one.Animate();
			seen.nearest = (std::min)(seen.nearest, robot.Forward());
			seen.farthest = (std::max)(seen.farthest, robot.Forward());
			seen.brightest = (std::max)(seen.brightest, robot.robot.material.Light());
			seen.darkest = (std::min)(seen.darkest, robot.robot.material.Light());
			AdvanceTime(kFrameSeconds);
		}
		return seen;
	}

	void DeathScreenTest::LetDie(DyingRobot& robot)
	{
		robot.diedAt = TimeNow();
		robot.robot.actor.SetLifeState(LifeState::kDying);
	}

	// The plugin has noticed the death.
	void DeathScreenTest::Keep(DyingRobot& robot)
	{
		g_deathScreen.Keep(robot.Id(), &robot.robot.actor, TimeNow(), "test");
	}

	void DeathScreenTest::WatchWithoutHelp()
	{
		GlassSeen seen = Watch(1, robots_[0]);
		Check(seen.IsUsual() && robots_[0].IsUntouched(), "alive: nothing is touched");
		LetDie(robots_[1]);
		seen = Watch(1, robots_[1]);
		Tell("without the mod's help: the glass at %.1f to %.1f, brightness up to %.2f", seen.nearest, seen.farthest,
		     seen.brightest);
		Check(seen.nearest < 6 && seen.brightest > 0.8f, "the game's own death: the glass flashes and is pulled back");
	}

	void DeathScreenTest::KeepGlass()
	{
		DyingRobot& robot = robots_[0];
		LetDie(robot);
		Keep(robot);
		const GlassSeen seen = Watch(3, robot);
		Tell("with it: the glass at %.1f to %.1f, brightness %.3f to %.3f", seen.nearest, seen.farthest, seen.darkest,
		     seen.brightest);
		Check(seen.IsUsual() && insides::KeepsGlassOf(robot.Id()),
		      "he dies: the glass stays where it was, and as bright as it was");
		Check(robot.moves.IsOtherControllerUntouched(), "another controller of the bone keeps its target");
		robot.moves.AddController();
		Watch(0.1, robot);
		Check(!robot.moves.IsAddedControllerUntouched(), "one that is added later is taken too");
	}

	void DeathScreenTest::ComeToLife()
	{
		DyingRobot& robot = robots_[0];
		robot.diedAt = -1;
		robot.robot.actor.SetLifeState(LifeState::kAlive);
		Watch(0.5, robot);
		const GlassSeen seen = Watch(0.5, robot);
		Check(robot.IsUntouched() && robot.moves.IsAddedControllerUntouched() && seen.IsUsual() &&
		          !insides::KeepsGlassOf(robot.Id()),
		      "alive again: the animations have his glass back");
		robot.moves.RemoveAddedController();
	}

	// The animation has already begun when the plugin notices it.
	void DeathScreenTest::NoticeTooLate()
	{
		DyingRobot& robot = robots_[0];
		LetDie(robot);
		AdvanceTime(0.07);
		robot.Animate();
		Keep(robot);
		const GlassSeen seen = Watch(1, robot);
		Check(seen.IsUsual(), "noticed too late: the glass is put back to its usual place and light");
		g_deathScreen.Leave();
		Check(robot.IsUntouched() && robot.Forward() < 13 && robot.robot.material.Light() < 0.01f,
		      "a save is loaded: everything as the game wants it");
	}

	// The game deletes the 3D while the plugin holds parts of it.
	void DeathScreenTest::UnloadRobot()
	{
		DyingRobot& robot = robots_[0];
		Keep(robot);
		robot.robot.LoseModel();
		engine::LetGo(&robot.robot.bone);
		engine::LetGo(&robot.robot.material);
		TakeFreedObjects();
		Watch(0.5, robot);
		Check(!insides::KeepsGlassOf(robot.Id()) && TakeFreedObjects() == 2 && robot.moves.IsUntouched(),
		      "the robot is unloaded: his parts have their controllers back, and are freed by us, the last one who had "
		      "them");
	}

	void DeathScreenTest::KeepWhatIsThere()
	{
		for (DyingRobot* robot : {&robots_[2], &robots_[3]})
			LetDie(*robot);
		for (DyingRobot* robot : {&robots_[2], &robots_[3]})
			Keep(*robot);
		const GlassSeen withoutBone = Watch(1, robots_[2]);
		const GlassSeen withoutMaterial = Watch(0.1, robots_[3]);
		Check(withoutBone.brightest < 0.05f && withoutMaterial.nearest > kUsualForward - 0.1f,
		      "without that bone, or without a material: the other part is still kept");
	}

	void DeathScreenTest::SwitchOff()
	{
		g_config.deathScreen = false;
		Watch(0.1, robots_[2]);
		Check(!insides::KeepsGlassOf(robots_[2].Id()) && !insides::KeepsGlassOf(robots_[3].Id()),
		      "switched off in the menu: nothing is kept any more");
		Keep(robots_[1]);
		Check(!insides::KeepsGlassOf(robots_[1].Id()), "and nothing new either");
		g_config.deathScreen = true;
	}
}

void TestDeathScreen()
{
	static DeathScreenTest test;
	test.Run();
}

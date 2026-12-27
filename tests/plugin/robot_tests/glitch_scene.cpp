// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See glitch_scene.h.
#include "glitch_scene.h"

#include "idle_movement.h"
#include "made_up_game/made_up_time.h"
#include "plugin_insides.h"
#include "shared/checks.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace
{
	using namespace made_up_game;

	constexpr uint32_t kFirstId = 0x00155DC1;
	constexpr double kFrameSeconds = 1 / 60.0;
	constexpr double kCrackleSeconds = 0.4;
	constexpr double kPhase = 4.1;  // between two robots in their movement

	// A glass that shines less than this is seen to be dark for a moment.
	constexpr float kDark = 0.0325f;
	constexpr double kDarkApart = 1.5;  // seconds: what is closer together is one drop with a flicker

	// So long a picture has to be at rest before what comes is another roll.
	constexpr double kRestOfGame = 0.4;
	constexpr double kRestSeen = 0.45;
	constexpr double kRestInDrawing = 1;
}

GlitchScene::GlitchScene()
{
	std::vector<GameObject*> actors;
	for (int i = 0; i < kRobots; ++i)
	{
		Robot& robot = robots.emplace_back(kFirstId + i, game.room);
		robot.glass.SetMaterial(&robot.material);
		game.Add(robot.actor);
		actors.push_back(&robot.actor);
		Robot& owner = robots[(std::min)(i, kWatched - 1)];
		robot.glass.SetTexturing(&owner.picturePlace.Texturing());
		if (&owner != &robot)
			++owner.picturePlace.Texturing().Holders();
	}
	game.actors.Set(actors, {});
	MoveInStep(false);
}

void GlitchScene::Run(double seconds)
{
	for (int left = static_cast<int>(ceil(seconds / kFrameSeconds - 1e-6)); left > 0; --left)
	{
		DoFrame();
		AdvanceTime(kFrameSeconds);
	}
}

void GlitchScene::RunStanding(double seconds)
{
	standsStill_ = true;
	Run(seconds);
	standsStill_ = false;
}

void GlitchScene::StartAnew()
{
	RunStanding(1.5);
	for (Watch& watch : watch_)
	{
		watch.rollsOfGame = 0;
		watch.rollsSeen = 0;
	}
	events.clear();
	game.audio.requested.clear();
	gameCracklesHeard = 0;
	gameCracklesStopped = 0;
	rollsInDrawing = 0;
}

void GlitchScene::SetIdle(GameObject* idle)
{
	for (Robot& robot : robots)
		robot.actor.SetIdle(idle);
}

void GlitchScene::MoveInStep(bool inStep)
{
	for (int i = 0; i < kRobots; ++i)
		watch_[i].phase = inStep ? 0 : i * kPhase;
}

// The plugin has its turn first, then the game moves its animations on, then it draws.
void GlitchScene::DoFrame()
{
	const double now = TimeNow();
	g_pictureRolls.Frame(now);
	g_crackleWatcher.Frame(now);
	LookAtDrawing(now);
	AskForSlips(now);
	CareForCrackles(now);
	for (int i = 0; i < kWatched; ++i)
		Animate(i, now);
}

void GlitchScene::LookAtDrawing(double now)
{
	if (drawnLive == kNobody)
		return;
	const engine::Placement roll = insides::RollInDrawing(robots[drawnLive].actor.Id(), now);
	if (!idle_movement::IsAway(roll, 0))
		return;
	rollsInDrawing += now - lastRollInDrawing_ > kRestInDrawing;
	lastRollInDrawing_ = now;
	farthestInDrawing = (std::max)(farthestInDrawing, fabsf(roll.high - 1));
}

void GlitchScene::AskForSlips(double now)
{
	for (int i = 0; i < kDrawnFaces && facesAreDrawn; ++i)
	{
		if (insides::ShouldSlip(robots[i].actor.Id(), now))
			events.push_back({i, kSlip, now});
	}
}

uint32_t GlitchScene::StartCrackle(int robot)
{
	PlayingSound* sound = game.audio.Start(CracklePath(3), VoiceState::kHeard);
	game.audio.SetSource(*sound, robots[robot].glass);
	crackles_.push_back({sound, TimeNow()});
	return sound->key;
}

void GlitchScene::CareForCrackles(double now)
{
	for (Crackle& crackle : crackles_)
	{
		if (crackle.isStopped || !game.audio.IsStopped(*crackle.sound))
			continue;
		crackle.isStopped = true;
		++gameCracklesStopped;
	}
	for (Crackle& crackle : crackles_)
	{
		if (now - crackle.at <= kCrackleSeconds)
			continue;
		gameCracklesHeard += !crackle.isStopped;
		game.audio.End(crackle.sound);
	}
	const auto hasEnded = [](const Crackle& crackle) { return !crackle.sound; };
	crackles_.erase(std::remove_if(crackles_.begin(), crackles_.end(), hasEnded), crackles_.end());
}

void GlitchScene::Animate(int i, double now)
{
	Robot& robot = robots[i];
	const double seconds = fmod(now + watch_[i].phase, idle_movement::kSeconds);
	const double before = fmod(now - kFrameSeconds + watch_[i].phase, idle_movement::kSeconds);
	engine::Placement place;
	float light = engine::kRobotGlassLight;
	if (!standsStill_)
	{
		place = idle_movement::PlaceAt(seconds);
		light = idle_movement::LightAt(seconds);
		for (double at : idle_movement::CrackleTimes())
		{
			if (before < at && seconds >= at)
				StartCrackle(i);
		}
	}
	robot.light.Write(light);
	robot.picturePlace.Write(place);
	LookAt(i, idle_movement::IsAway(place), now);
}

void GlitchScene::LookAt(int i, bool isRolledByGame, double now)
{
	Watch& watch = watch_[i];
	if (robots[i].material.Light() < kDark)
	{
		if (now - watch.lastDark > kDarkApart)
			events.push_back({i, kLightDrop, now});
		watch.lastDark = now;
	}

	if (isRolledByGame)
		watch.lastRolledByGame = now;
	if (isRolledByGame && !watch.isRolledByGame)
		++watch.rollsOfGame;
	watch.isRolledByGame = now - watch.lastRolledByGame <= kRestOfGame;

	const bool isAway = idle_movement::IsAway(robots[i].picturePlace.Seen());
	if (isAway)
		watch.lastSeenRolling = now;
	if (isAway && !watch.isSeenRolling)
	{
		++watch.rollsSeen;
		events.push_back({i, kRoll, now});
	}
	watch.isSeenRolling = now - watch.lastSeenRolling <= kRestSeen;
}

std::vector<GlitchScene::Event> GlitchScene::EventsOf(int robot) const
{
	std::vector<Event> its;
	std::copy_if(events.begin(), events.end(), std::back_inserter(its),
	             [robot](const Event& event) { return event.robot == robot; });
	return its;
}

int GlitchScene::Count(Kind kind) const
{
	return static_cast<int>(
		std::count_if(events.begin(), events.end(), [kind](const Event& event) { return event.kind == kind; }));
}

void GlitchScene::TellAll(const char* what) const
{
	std::string counts;
	for (int i = 0; i < kWatched; ++i)
	{
		int ofKind[kKinds] = {};
		for (const Event& event : EventsOf(i))
			++ofKind[event.kind];
		counts += "  " + std::to_string(ofKind[kSlip]) + "/" + std::to_string(ofKind[kRoll]) + "/" +
		          std::to_string(ofKind[kLightDrop]);
	}
	Tell("%s:%s (slips/rolls/light); the game rolled %d times; its crackles heard %d, stopped %d; ours %d", what,
	     counts.c_str(), RollsOfGame(0), gameCracklesHeard, gameCracklesStopped, OurCrackles());
}

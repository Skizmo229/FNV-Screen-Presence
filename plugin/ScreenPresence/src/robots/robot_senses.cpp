// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See robot_senses.h. All times are in seconds, and life is counted from 0 to 1.
#include "robot_senses.h"

#include "../effects/death_screen.h"
#include "../effects/random_glitches.h"
#include "../effects/sound_effects.h"
#include "../engine/memory.h"
#include "../engine/references.h"
#include "../settings/config.h"
#include "../util/log.h"
#include "../util/random.h"
#include "cracked_screens.h"
#include "pulse_scramble.h"

#include <algorithm>
#include <cmath>

namespace
{
	// The time between two looks, in case one is very late.
	constexpr double kShortestStep = 0.02;
	constexpr double kLongestStep = 0.5;

	// ---- hits
	constexpr double kLeastHit = 0.003;          // less than that is a rounding error
	constexpr double kMomentSeconds = 0.5;       // hits within about that time count together
	constexpr double kBetweenHardHits = 1.2;
	constexpr double kRoundingOfPercent = 0.001;  // a hit of just as much as the setting says is a hard one
	// Not so much that the face can't be made out.
	constexpr PictureSlip kSlipOfHardHit = {0.75, 0.65};
	constexpr PictureSlip kSlipOfDeath = {0.75, 0.4};
	// Of a pulse: seen when the face comes through the snow, and for a moment after it.
	constexpr PictureSlip kSlipOfPulse = {0.95, 0.6};

	// ---- a badly damaged robot: its picture fails for a moment again and again
	constexpr Range kFirstFailure = {1, 4};
	constexpr Range kBetweenFailures = {2, 6};   // half as long when only half as much life is left as the setting says
	constexpr Range kFailureStrength = {0.6, 0.9};
	constexpr Range kFailureLasts = {0.25, 0.55};
	constexpr double kFailureCrackles = 0.4;     // how often it is heard

	// ---- the random glitches (effects/random_glitches.h)
	constexpr Range kGlitchStrength = {0.55, 0.75};
	constexpr Range kGlitchLasts = {0.3, 0.5};

	// ---- dying
	constexpr double kEyesShutFor = 0.6;         // before the screen goes off
	constexpr double kLongestLastWords = 8;
	constexpr double kEyesShutAfterWords = 0.45;

	int EitherWay()
	{
		return Chance(0.5) ? -1 : 1;
	}

	// How much of a life within a moment makes a hit a hard one.
	double HardHit()
	{
		return g_config.heavyHitPercent / 100.0 - kRoundingOfPercent;
	}

	void Crackle(void* ref, float distance, bool isLoud)
	{
		const auto crackle = isLoud ? sound_effects::Crackle::kLoud : sound_effects::Crackle::kSoft;
		if (distance < sound_effects::ReachOf(crackle))
			sound_effects::PlayCrackle(ref, crackle);
	}
}

PictureSlip AsSettingsSay(const PictureSlip& slip)
{
	return {slip.strength * g_config.glitchStrength / 100.0, slip.seconds * g_config.glitchLength / 100.0};
}

// False if there is nothing to be seen of it now.
bool RobotSenses::See(void* ref, Sight& sight)
{
	return engine::Guarded(false, [ref, &sight] {
		if (!engine::ViewFrom(ref, sight.view))
			return false;
		const bool isCreature = engine::IsCreature(ref);  // else a screen on a wall
		sight.state = isCreature ? engine::StateOf(ref) : engine::ActorState::kCalm;
		sight.isAlerted = isCreature && engine::IsAlerted(ref);
		sight.health = isCreature ? engine::HealthOf(ref) : 1;
		sight.screen = isCreature ? engine::ScreenConditionOf(ref) : 1;
		return true;
	});
}

void RobotSenses::MeetNew(uint32_t id, double health, double now)
{
	*this = RobotSenses{};
	id_ = id;
	health_ = health;
	failsAt_ = now + RandomBetween(kFirstFailure);
}

RobotSenses::News RobotSenses::Look(const SensingRobot& robot, double now)
{
	News news;
	Sight sight = {};
	if (engine::FormById(robot.id) != robot.ref || !See(robot.ref, sight))
		return news;
	const bool isNew = robot.id != id_;
	if (isNew)
		MeetNew(robot.id, sight.health, now);
	const double passed = std::clamp(now - lookedAt_, kShortestStep, kLongestStep);
	lookedAt_ = now;
	isSuspicious_ = g_config.suspicious && sight.isAlerted && !robot.isRed;
	const bool wasDown = isDown_;
	isDown_ = sight.state == engine::ActorState::kDown || sight.health <= 0;
	if (isDown_ && !wasDown && !isNew)
		Die(robot, sight, now, news);
	gaze_ = eyes_.Next(sight.view, passed, robot.isRed, now);
	const double lost = health_ - sight.health;
	health_ = sight.health;
	if (!isDown_)
	{
		FeelHits(robot, sight, lost, passed, now, news);
		SufferDamage(robot, sight, now, news);
		if (!robot.isBigScreen)
			TakeRandomGlitch(robot.id, now, news);
	}
	BreakGlass(robot, sight, isNew, news);
	if (g_pulseScramble.Covers(robot.id))
		news.slip = kSlipOfPulse;
	news.slip = AsSettingsSay(news.slip);
	return news;
}

// It has died since the last look: the last hit.
void RobotSenses::Die(const SensingRobot& robot, const Sight& sight, double now, News& news)
{
	diedAt_ = now;
	if (!g_config.deathScreen)
		return;
	g_deathScreen.Keep(robot.id, robot.ref, now, robot.kind);  // the game's own animation would hide the rest
	news.hitWay = EitherWay();
	const double lost = health_ - (std::max)(sight.health, 0.0);
	if (!g_config.heavyHits || lost <= HardHit())
		return;
	news.slip = kSlipOfDeath;
	Crackle(robot.ref, sight.view.distance, true);
}

void RobotSenses::FeelHits(const SensingRobot& robot, const Sight& sight, double lost, double passed, double now,
                           News& news)
{
	lostLately_ = lostLately_ * exp(-passed / kMomentSeconds) + (std::max)(lost, 0.0);
	if (lost <= kLeastHit)
		return;
	if (g_config.hitFlinch)
		news.hitWay = EitherWay();
	if (!g_config.heavyHits || lostLately_ <= HardHit() || now - hardHitAt_ <= kBetweenHardHits)
		return;
	hardHitAt_ = now;
	news.isHardHit = true;
	news.slip = kSlipOfHardHit;
	Log("%s: %08X took %.0f %% of his life at once: his screen glitches", robot.kind, robot.id, lostLately_ * 100);
	Crackle(robot.ref, sight.view.distance, true);
}

void RobotSenses::SufferDamage(const SensingRobot& robot, const Sight& sight, double now, News& news)
{
	const double little = g_config.lowHealthPercent / 100.0;
	const bool isBroken = cracks_.stage == crt_glass::kShattered;
	if (!g_config.lowHealth || (sight.health >= little && !isBroken) || now < failsAt_)
		return;
	const bool isWorse = sight.health < little / 2;
	failsAt_ = now + RandomBetween(kBetweenFailures) * (isWorse ? 0.5 : 1);
	news.slip.strength = (std::max)(news.slip.strength, RandomBetween(kFailureStrength));
	news.slip.seconds = (std::max)(news.slip.seconds, RandomBetween(kFailureLasts));
	if (Chance(kFailureCrackles))
		Crackle(robot.ref, sight.view.distance, false);
}

// Its screen has been hit, or repaired.
void RobotSenses::BreakGlass(const SensingRobot& robot, const Sight& sight, bool isNew, const News& news)
{
	if (robot.isBigScreen)
		return;
	const crt_glass::CrackLook before = cracks_;
	cracks_ = g_crackedScreens.LookOf(robot.id, sight.screen);
	if (!isNew && cracks_.stage > before.stage && !news.isHardHit)  // that one has crackled already
		Crackle(robot.ref, sight.view.distance, true);
}

// One of the glitches that come now and then to every robot, unless something else happens to its picture already.
void RobotSenses::TakeRandomGlitch(uint32_t id, double now, News& news)
{
	if (news.slip.strength > 0)
		g_randomGlitches.Postpone(id, now);
	else if (g_randomGlitches.ShouldSlip(id, now))
		news.slip = {RandomBetween(kGlitchStrength), RandomBetween(kGlitchLasts)};
}

bool RobotSenses::WasStruck(uint32_t id, void* ref) const
{
	if (id != id_ || engine::FormById(id) != ref)
		return false;
	return engine::Guarded(false, [this, ref] {
		if (!engine::IsCreature(ref))
			return false;
		const double health = engine::HealthOf(ref);
		const bool isDown = engine::StateOf(ref) == engine::ActorState::kDown || health <= 0;
		return isDown != isDown_ || (!isDown && health < health_ - kLeastHit);
	});
}

bool RobotSenses::IsScreenOn(bool talks, double now)
{
	const double sinceDeath = now - diedAt_;
	if (isDown_ && talks && sinceDeath < kLongestLastWords)
		talkedAt_ = now;
	if (!isDown_ || !g_config.deathScreen)
		return true;
	return sinceDeath < kEyesShutFor || now - talkedAt_ < kEyesShutAfterWords;
}

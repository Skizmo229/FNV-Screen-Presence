// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See pulse_scramble.h.
#include "pulse_scramble.h"

#include "../effects/sound_effects.h"
#include "../engine/actors.h"
#include "../engine/memory.h"
#include "../engine/pulse_hits.h"
#include "../engine/references.h"
#include "../engine/scene.h"
#include "../engine/textures.h"
#include "../faces/face_limits.h"
#include "../util/log.h"
#include "cracked_screens.h"
#include "face_changes.h"
#include "face_names.h"
#include "faceless_pictures.h"
#include "robot_limits.h"

#include <algorithm>
#include <utility>

// never destroyed: the game may still show its copies while it exits
PulseScramble& g_pulseScramble = *new PulseScramble;

namespace
{
	constexpr double kSnowOfDyingSeconds = 0.5;   // its eyes shut meanwhile, and then its screen goes off
	constexpr double kBetweenCrackles = 1;        // for a robot that is hit again and again
	constexpr int kMostCrackles = 2;              // in one frame: ten robots at once would be a noise

	// When the face comes through: parts of all the time.
	struct Glimpse
	{
		double from;
		double to;
	};
	constexpr Glimpse kGlimpses[] = {{0.40, 0.46}, {0.60, 0.69}, {0.80, 0.92}};
}

int PulseScramble::PictureAt(double seconds, double allSeconds, uint32_t robot)
{
	const double part = seconds / allSeconds;
	for (const Glimpse& glimpse : kGlimpses)
		if (part >= glimpse.from && part < glimpse.to)
			return kFace;
	// an uneven order, so that the few pictures of snow aren't told apart
	const int step = static_cast<int>(seconds / face::kStepSeconds);
	return step * 7 + step / 3 + static_cast<int>(robot % 4);
}

void PulseScramble::Frame(double now)
{
	copies_.Clean();
	cracklesInFrame_ = 0;
	const std::vector<uint32_t> hits = engine::TakePulseHits();
	if (!g_config.pulseScramble)
	{
		Leave();
		return;
	}
	waiting_.insert(waiting_.end(), hits.begin(), hits.end());
	for (uint32_t robot : std::exchange(waiting_, {}))
		Hit(robot, now);
	for (size_t i = scrambled_.size(); i-- > 0;)
		if (!Continue(scrambled_[i], now))
			scrambled_.erase(scrambled_.begin() + i);
}

bool PulseScramble::Covers(uint32_t robot) const
{
	const auto isIt = [robot](const Scrambled& scrambled) { return scrambled.robot == robot; };
	return std::any_of(scrambled_.begin(), scrambled_.end(), isIt);
}

void PulseScramble::Leave()
{
	for (const Scrambled& scrambled : scrambled_)
		scrambled.copy->TakeOff(scrambled.robot, scrambled.ref);
	scrambled_.clear();
	waiting_.clear();
}

// False if it isn't here, or has no screen with a picture.
bool PulseScramble::LookAt(uint32_t robot, Struck& struck)
{
	return engine::Guarded(false, [robot, &struck] {
		void* ref = engine::LoadedHere(robot);
		if (!ref || !engine::IsCreature(ref))
			return false;
		void* screen = engine::PictureShaderOf(engine::GlassOf(ref));
		const char* path = engine::PathIfLoaded(engine::TextureOn(screen));
		FaceName name;
		if (!path || !ReadFaceName(path, name))
			return false;
		struck = {ref, screen, engine::StateOf(ref) == engine::ActorState::kDown, &ColourOf(name)};
		return true;
	});
}

void PulseScramble::Hit(uint32_t robot, double now)
{
	Struck struck = {};
	if (g_faceChanges.IsChanging(robot) || !LookAt(robot, struck))
		return;
	for (Scrambled& scrambled : scrambled_)
	{
		if (scrambled.robot != robot)
			continue;
		scrambled.began = now;
		Crackle(scrambled, now);
		return;
	}
	if (struck.isDown && !g_config.deathScreen)
		return;  // the game's own flash
	if (scrambled_.size() >= kMostRobots)
		return;
	FacelessPictures& pictures = FacelessPicturesFor(*struck.colour);
	if (!pictures.AreReady())
	{
		pictures.MakeNext();
		waiting_.push_back(robot);  // some frames later
		return;
	}
	Scrambled scrambled = {&copies_.TakeFree(), robot, struck.ref, now, kLongAgo, struck.colour};
	scrambled.copy->PutOn(struck.screen);
	Crackle(scrambled, now);
	Log("pulse: %08X is hit: snow", robot);
	scrambled_.push_back(scrambled);
}

void PulseScramble::Crackle(Scrambled& scrambled, double now)
{
	if (now - scrambled.crackledAt < kBetweenCrackles || ++cracklesInFrame_ > kMostCrackles)
		return;
	scrambled.crackledAt = now;
	sound_effects::PlayCrackle(scrambled.ref, sound_effects::Crackle::kLoud);
}

// Whether its screen still shows our copy: the game may have loaded the robot again, or given it another face.
bool PulseScramble::IsStillThere(const Scrambled& scrambled, bool& isDown)
{
	return engine::Guarded(false, [&scrambled, &isDown] {
		void* ref = engine::FormById(scrambled.robot);
		if (!ref || ref != scrambled.ref)
			return false;
		isDown = engine::StateOf(ref) == engine::ActorState::kDown;
		return scrambled.copy->Is(engine::TextureOn(engine::PictureShaderOf(engine::GlassOf(ref))));
	});
}

// False when it is over.
bool PulseScramble::Continue(Scrambled& scrambled, double now)
{
	bool isDown = false;
	const bool isThere = IsStillThere(scrambled, isDown);
	const double seconds = now - scrambled.began;
	const double all = g_config.pulseSeconds;
	if (!isThere || seconds >= (isDown ? kSnowOfDyingSeconds : all))
	{
		scrambled.copy->TakeOff(scrambled.robot, scrambled.ref);
		return false;
	}
	const int picture = PictureAt(seconds, all, scrambled.robot);
	g_crackedScreens.Keep(scrambled.robot, CrackedScreens::Use::kSnow);
	if (picture == kFace && !isDown)
	{
		scrambled.copy->ShowWhatIsBehind();
		return true;
	}
	IDirect3DTexture9* const snow = FacelessPicturesFor(*scrambled.colour).Snow((std::max)(picture, 0));
	scrambled.copy->SetPicture(
		g_crackedScreens.Show(scrambled.robot, CrackedScreens::Use::kSnow, snow, false, now));
	return true;
}

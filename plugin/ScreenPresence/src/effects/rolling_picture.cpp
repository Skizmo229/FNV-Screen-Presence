// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See rolling_picture.h.
#include "rolling_picture.h"

#include "../engine/actors.h"
#include "../engine/game_data.h"
#include "../engine/idles.h"
#include "../engine/references.h"
#include "../settings/config.h"
#include "../util/log.h"
#include "../util/random.h"
#include "random_glitches.h"

#include <algorithm>
#include <cmath>

namespace
{
	// Further from rest than this, a picture is seen to roll. The game's animations never quite come to rest.
	constexpr float kRestTolerance = 0.05f;

	// What the game does to a picture is over when nothing of it has been there for so long: within a roll, the picture
	// comes to rest for moments.
	constexpr double kRestSeconds = 0.5;

	// On a big screen, a picture that is out of its place for a single frame doesn't roll. At the end of the game's
	// animations it is a whole turn further than at their beginning, which looks the same. With each new line they start
	// anew, and the game mixes both for one frame: half way between them, the picture is half a screen off (seen in the
	// game).
	constexpr int kFramesOfRoll = 3;

	// How much of the light has to be missing or too much to be a flicker: it is never quite steady either.
	constexpr float kFlickerShare = 0.08f;

	// Whoever draws a picture says so in every frame. After so long without that, it rolls on the glass again.
	constexpr double kDrawnSeconds = 0.15;

	// When the game's rolls on a big screen are seen, in shares of the setting BigScreenRollEvery: the first one after
	// the screen has come into sight, each of the others after the one before was planned, and the shortest pause.
	constexpr double kFirstRollFrom = 0.2;
	constexpr double kFirstRollTo = 1.2;
	constexpr double kNextRollFrom = 0.5;
	constexpr double kNextRollTo = 1.5;
	constexpr double kShortestPause = 0.3;

	constexpr engine::Light kSteadyLight = {
		engine::kRobotGlassLight, engine::kRobotGlassLight, engine::kRobotGlassLight};

	bool IsRolled(const engine::Placement& placement)
	{
		const auto isOff = [](float distance) { return fabsf(distance) > kRestTolerance; };
		return isOff(placement.u - roundf(placement.u)) || isOff(placement.v - roundf(placement.v)) ||
		       isOff(placement.turn) || isOff(placement.wide - 1) || isOff(placement.high - 1);
	}

	bool Flickers(const engine::Light& light)
	{
		return fabsf(light[0] - kSteadyLight[0]) > kFlickerShare * kSteadyLight[0];
	}

	// Whether it belongs to this movement of a robot that its picture rolls.
	bool RollsWith(uint32_t idle)
	{
		return engine::IdList(engine::kIdlesWithRoll).Has(idle) ||
		       engine::IsFromAddOn(idle, engine::kIdleInAddOn_HeadTwitch);
	}

	// Whether what the game does to the picture of this robot belongs to what it does: it is hit, or it dies.
	bool BelongsToMovement(void* robot)
	{
		if (engine::IsDown(robot))
			return true;
		if (!g_config.hitRolls)
			return false;
		const engine::Idles idles = engine::IdlesOn(robot);
		return RollsWith(idles.playing) || RollsWith(idles.next);
	}

	bool OneIsDown(const std::vector<uint32_t>& robots)
	{
		return std::any_of(robots.begin(), robots.end(), [](uint32_t id) {
			const void* robot = engine::FormById(id);
			return robot && engine::IsDown(robot);
		});
	}
}

bool RollingPicture::Take(const FoundPicture& found, double now)
{
	if (!place_.Take(found.texturing))
		return false;
	owners_.clear();
	isOnBigScreen_ = found.isOnBigScreen;
	isFace_ = found.isFace;
	lightIsReleased_ = false;
	shown_ = {};
	drawnUntil_ = kNever;
	glitches_.Stop();
	gameSeenUntil_ = kNever;
	framesRolled_ = 0;
	gameRolls_ = false;
	gameRollIsShown_ = false;
	lastRolledAt_ = now;
	PlanGameRoll(now);
	return true;
}

void RollingPicture::GiveBack()
{
	light_.ShowWanted();
	light_.GiveBack();
	place_.GiveBack();
}

bool RollingPicture::IsOn(uint32_t id) const
{
	return std::find(owners_.begin(), owners_.end(), id) != owners_.end();
}

void RollingPicture::TakeLight(void* material)
{
	if (!lightIsReleased_)
		light_.Take(material);
}

void RollingPicture::ReleaseLight()
{
	light_.GiveBack();
	lightIsReleased_ = true;
}

void RollingPicture::PlayGlitches(double now)
{
	const engine::Light wanted = light_.IsTaken() ? light_.Wanted() : kSteadyLight;
	const bool gameActs = IsRolled(place_.Wanted()) || Flickers(wanted) || now < gameSeenUntil_;
	if (gameActs && ShowsGame(now))
	{
		Show(place_.Wanted(), now);
		light_.Show(wanted);
		return;
	}
	if (!OneIsDown(owners_))
		StartGlitches(now);
	const float lightLeft = glitches_.LightAt(now);
	engine::Light light = kSteadyLight;
	for (float& color : light)
		color *= lightLeft;
	Show(glitches_.PlacementAt(now), now);
	light_.Show(light);
}

// If it is the turn of a robot with this picture, its glitch begins.
void RollingPicture::StartGlitches(double now)
{
	for (uint32_t id : owners_)
	{
		const RandomGlitches::Glitch glitch = g_randomGlitches.StartOnGlass(id, now, light_.IsTaken());
		if (glitch == RandomGlitches::kRoll)
			glitches_.StartRoll(now);
		else if (glitch == RandomGlitches::kLightDrop)
			glitches_.StartLightDrop(now);
	}
}

// What belongs to a movement may go on for a moment after it.
bool RollingPicture::ShowsGame(double now)
{
	if (g_config.originalGlitches)
		return true;
	for (uint32_t id : owners_)
	{
		void* robot = engine::FormById(id);
		if (robot && BelongsToMovement(robot))
			gameSeenUntil_ = now + kRestSeconds;
	}
	return now < gameSeenUntil_;
}

void RollingPicture::FollowGame(double now, BigScreenRollCounts& counts)
{
	framesRolled_ = IsRolled(place_.Wanted()) ? std::min(framesRolled_ + 1, kFramesOfRoll) : 0;
	if (framesRolled_)
	{
		if (!gameRolls_ && framesRolled_ == kFramesOfRoll)
			BeginGameRoll(now, counts);
		lastRolledAt_ = now;
	}
	if (gameRolls_ && now - lastRolledAt_ > kRestSeconds)
		EndGameRoll(now);
	Show(gameRollIsShown_ ? place_.Wanted() : engine::Placement{}, now);
}

// Decides whether this roll is seen.
void RollingPicture::BeginGameRoll(double now, BigScreenRollCounts& counts)
{
	gameRolls_ = true;
	gameRollIsShown_ = g_config.bigScreenRolls && now >= nextGameRollAt_;
	if (!gameRollIsShown_)
	{
		++counts.heldBack;
		return;
	}
	++counts.shown;
	Log("rolls: %08X's picture rolls", FirstOwner());
}

// If it was seen, plans the next one.
void RollingPicture::EndGameRoll(double now)
{
	if (gameRollIsShown_)
	{
		const int every = g_config.bigScreenRollEvery;
		nextGameRollAt_ = std::max(nextGameRollAt_ + every * RandomBetween(kNextRollFrom, kNextRollTo),
		                           now + every * kShortestPause);
	}
	gameRolls_ = false;
	gameRollIsShown_ = false;
}

void RollingPicture::PlanGameRoll(double now)
{
	nextGameRollAt_ = now + g_config.bigScreenRollEvery * RandomBetween(kFirstRollFrom, kFirstRollTo);
}

void RollingPicture::RollInDrawing(double now, crt_glass::View& view)
{
	drawnUntil_ = now + kDrawnSeconds;
	if (shown_.turn == 0)
		view.roll = {shown_.u, shown_.v, shown_.wide, shown_.high};
}

// Shows the picture so on the glass, or leaves that to whoever draws it. A drawing can't turn: then the glass does.
void RollingPicture::Show(const engine::Placement& placement, double now)
{
	shown_ = placement;
	const bool rollsInDrawing = now < drawnUntil_ && placement.turn == 0;
	place_.Show(rollsInDrawing ? engine::Placement{} : placement);
}

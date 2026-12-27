// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See death_screen.h.
#include "death_screen.h"

#include "../engine/actors.h"
#include "../engine/game_data.h"
#include "../engine/memory.h"
#include "../engine/references.h"
#include "../engine/scene.h"
#include "../settings/config.h"
#include "../util/log.h"
#include "picture_rolls.h"

#include <algorithm>
#include <cmath>

namespace
{
	constexpr int kMostSteps = 6;  // from the glass up to its bone

	// Further than this from its usual place, size or light, the glass is already moved by the death animation.
	constexpr float kPlaceTolerance = 0.5f;
	constexpr float kScaleTolerance = 0.01f;
	constexpr float kBrightestUsual = 0.12f;

	// A robot without any life left counts as dead here (robots/robot_senses.h), even if the game hasn't marked it so
	// yet. For so many seconds the game isn't asked.
	constexpr double kUntilMarkedDead = 1;

	bool IsMovedByDeath(const engine::BonePlace& place)
	{
		return fabsf(place.y - engine::kRobotGlassPlace.y) > kPlaceTolerance ||
		       fabsf(place.scale - 1) > kScaleTolerance;
	}
}

DeathScreen g_deathScreen;

void DeathScreen::Keep(uint32_t robot, void* ref, double now, const char* kind)
{
	if (!g_config.deathScreen || Keeps(robot))
		return;
	KeptGlass& kept = kept_.Free();
	kept.robot = robot;
	kept.ref = ref;
	kept.diedAt = now;
	g_pictureRolls.ReleaseLight(robot);
	if (!Take(kept))
	{
		g_pictureRolls.AllowLight(robot);
		return;
	}
	Log("%s: %08X dies: his glass stays (%s%s)", kind, robot, kept.bone.IsTaken() ? "place " : "",
	    kept.light.IsTaken() ? "light" : "");
	kept_.UseFree();
}

void DeathScreen::Frame(double now)
{
	const bool look = lookTimer_.IsDue(now);
	for (size_t i = kept_.Count(); i-- > 0;)
	{
		KeptGlass& kept = kept_[i];
		if (!g_config.deathScreen || (look && !IsStillDead(kept, now)))
		{
			Drop(i);
			continue;
		}
		kept.bone.TakeNewControllers();
		kept.light.TakeNewControllers();
		HoldStill(kept);
	}
}

void DeathScreen::Leave()
{
	while (kept_.Count())
		Drop(kept_.Count() - 1);
	lookTimer_.Reset();
}

bool DeathScreen::Keeps(uint32_t robot) const
{
	return std::any_of(kept_.begin(), kept_.end(), [=](const auto& kept) { return kept->robot == robot; });
}

// Takes what there is of the bone and the light. False if there is neither.
bool DeathScreen::Take(KeptGlass& kept)
{
	const bool taken = engine::Guarded(false, [&] {
		kept.glass = engine::GlassOf(kept.ref);
		if (!kept.glass)
			return false;
		TakeBone(kept);
		TakeLight(kept);
		return kept.bone.IsTaken() || kept.light.IsTaken();
	});
	if (taken)
		HoldStill(kept);
	return taken;
}

void DeathScreen::TakeBone(KeptGlass& kept)
{
	void* bone = engine::ParentNamed(kept.glass, engine::kBone_RobotGlass, kMostSteps);
	if (!bone)
		return;
	kept.place = engine::PlaceOf(bone);
	if (IsMovedByDeath(kept.place))
		kept.place = engine::kRobotGlassPlace;
	kept.bone.Take(bone);
}

void DeathScreen::TakeLight(KeptGlass& kept)
{
	void* material = engine::MaterialOf(kept.glass);
	if (!material)
		return;
	kept.brightness = engine::LightIn(material);
	if (kept.brightness[0] > kBrightestUsual)
		kept.brightness.fill(engine::kRobotGlassLight);
	kept.light.Take(material);
}

void DeathScreen::HoldStill(KeptGlass& kept)
{
	kept.bone.Show(kept.place);
	kept.light.Show(kept.brightness);
}

// Whether it is still the same robot with the same glass, and still dead.
bool DeathScreen::IsStillDead(const KeptGlass& kept, double now)
{
	return engine::Guarded(false, [&] {
		if (engine::FormById(kept.robot) != kept.ref || engine::GlassOf(kept.ref) != kept.glass)
			return false;
		return now - kept.diedAt < kUntilMarkedDead || engine::StateOf(kept.ref) == engine::ActorState::kDown;
	});
}

// The game has this glass back, where its animations want it now.
void DeathScreen::Drop(size_t index)
{
	KeptGlass& kept = kept_[index];
	kept.bone.ShowWanted();
	kept.light.ShowWanted();
	kept.bone.GiveBack();
	kept.light.GiveBack();
	g_pictureRolls.AllowLight(kept.robot);
	kept_.SetFree(index);
}

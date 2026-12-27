// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See glass_overlays.h.
#include "glass_overlays.h"

#include "../engine/memory.h"
#include "../engine/references.h"
#include "../engine/scene.h"
#include "../settings/config.h"
#include "../util/log.h"

namespace
{
	constexpr int kMostParts = 8;  // of one kind on one screen

	// Hides these parts of a robot or screen, or shows them again. Returns how many it has hidden.
	int SetHidden(const void* ref, engine::NameList names, bool hidden)
	{
		void* parts[kMostParts];
		const int count = engine::PartsNamed(ref, names, parts, kMostParts);
		for (int i = 0; i < count; ++i)
			engine::SetHidden(parts[i], hidden);
		return hidden ? count : 0;
	}

	int ApplyToRobots()
	{
		engine::NearCreature creatures[engine::kMostCreatures];
		const int count = engine::CreaturesNear(creatures, engine::kAnyDistance);
		int hidden = 0;
		for (int i = 0; i < count; ++i)
			if (engine::GlassOf(creatures[i].ref))
				hidden += SetHidden(creatures[i].ref, engine::kParts_RobotReflection, !g_config.glassShine);
		return hidden;
	}

	int ApplyToBigScreens()
	{
		int hidden = 0;
		for (uint32_t id : engine::kBigScreens)
		{
			const void* screen = engine::LoadedHere(id);
			hidden += SetHidden(screen, engine::kParts_BigScreenReflections, !g_config.glassShine);
			hidden += SetHidden(screen, engine::kParts_BigScreenLine, !g_config.bigScreenLine);
		}
		return hidden;
	}

	// Makes everything that is here look as the settings say. Returns how many parts are hidden; negative if the player
	// is nowhere, or the game's memory couldn't be read.
	int ApplySettings()
	{
		return engine::Guarded(-1, [] {
			if (!engine::PlayerIsInWorld())
				return -1;
			const int onRobots = ApplyToRobots();
			return onRobots + ApplyToBigScreens();
		});
	}
}

GlassOverlays g_glassOverlays;

void GlassOverlays::Frame(double now)
{
	const bool allAreShown = g_config.glassShine && g_config.bigScreenLine;
	if (allAreShown && !someAreHidden_)
		return;
	if (!lookTimer_.IsDue(now))
		return;
	const int count = ApplySettings();
	if (count < 0)
		return;
	if (count != hiddenCount_)
		Log("glass: %d reflection(s) and light line(s) hidden", count);
	hiddenCount_ = count;
	someAreHidden_ = !allAreShown;
}

void GlassOverlays::Leave()
{
	lookTimer_.Reset();
	hiddenCount_ = 0;
}

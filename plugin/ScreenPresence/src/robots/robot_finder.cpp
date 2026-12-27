// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See robot_finder.h.
#include "robot_finder.h"

#include "../engine/memory.h"
#include "../engine/references.h"
#include "../engine/scene.h"
#include "../engine/textures.h"
#include "../settings/config.h"
#include "robot_limits.h"
#include "texture_copies.h"

namespace
{
	enum class Picture
	{
		kOther,
		kUsual,
		kAlert
	};

	Picture WhichPicture(const GroupPictures& pictures, const void* texture)
	{
		const char* path = engine::PathIfLoaded(texture);
		if (!path)
			return Picture::kOther;  // not on the graphics card yet: next time
		if (engine::EndsLike(path, pictures.usual))
			return Picture::kUsual;
		// with RedAlert=0 the red one is left as it is
		const bool isAlert = g_config.redAlert && *pictures.alert && engine::EndsLike(path, pictures.alert);
		return isAlert ? Picture::kAlert : Picture::kOther;
	}

	// Looks at one creature. False if it doesn't belong to the group.
	bool LookAt(const engine::NearCreature& creature, const GroupPictures& pictures, const TextureCopies& copies,
	            FoundRobot& robot)
	{
		void* screen = engine::PictureShaderOf(engine::GlassOf(creature.ref));
		const void* texture = engine::TextureOn(screen);
		if (!texture)
			return false;
		const engine::TextureCopy* copy = copies.Find(texture);
		const void* original = copy && copy->Original() ? copy->Original() : texture;
		const Picture picture = WhichPicture(pictures, original);
		if (!copy && picture == Picture::kOther)
			return false;
		robot.id = creature.id;
		robot.ref = creature.ref;
		robot.screen = screen;
		robot.distance = creature.distance;
		robot.state = engine::StateOf(creature.ref);
		robot.hasAlertPicture = picture == Picture::kAlert;
		robot.isAlerted = engine::IsAlerted(creature.ref);
		return true;
	}
}

int FindRobots(const GroupPictures& pictures, const TextureCopies& copies, FoundRobot* found, int most)
{
	return engine::Guarded(-1, [&] {
		engine::NearCreature creatures[engine::kMostCreatures];
		const int creatureCount = engine::CreaturesNear(creatures, kFarthestFace);
		int count = 0;
		for (int i = 0; i < creatureCount && count < most; ++i)
			if (LookAt(creatures[i], pictures, copies, found[count]))
				++count;
		return count;
	});
}

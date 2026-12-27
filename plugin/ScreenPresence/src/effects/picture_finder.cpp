// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See picture_finder.h.
#include "picture_finder.h"

#include "../engine/game_data.h"
#include "../engine/memory.h"
#include "../engine/references.h"
#include "../engine/scene.h"

namespace
{
	constexpr float kNear = 4500;  // 64 m; the pictures of robots further away are left to the game

	constexpr int kPicturesOnBigScreen = 8;  // at most
	constexpr const char* kHouseFile = "metalconsolescreenhouse.dds";
	constexpr const char* kYesManFile = "metalconsolescreenyesman.dds";

	// Adds the pictures of the robots nearby. Returns the new number of those found.
	int AddRobots(FoundPicture* found, int count)
	{
		engine::NearCreature creatures[engine::kMostCreatures];
		const int creatureCount = engine::CreaturesNear(creatures, kNear);
		for (int i = 0; i < creatureCount && count < kMostPictures; ++i)
		{
			const void* glass = engine::GlassOf(creatures[i].ref);
			if (void* texturing = engine::TexturingOf(glass))
				found[count++] = {creatures[i].id, texturing, engine::MaterialOf(glass), false, true};
		}
		return count;
	}

	// Adds all pictures of a big screen. They lie on top of each other, each on a part of its own.
	int AddBigScreen(uint32_t id, FoundPicture* found, int count)
	{
		const char* faceFile = engine::IdList(engine::kHouseScreens).Has(id) ? kHouseFile : kYesManFile;
		void* parts[kPicturesOnBigScreen];
		const int partCount = engine::PartsNamed(engine::LoadedHere(id), engine::kParts_BigScreenPictures, parts,
		                                         kPicturesOnBigScreen);
		for (int i = 0; i < partCount && count < kMostPictures; ++i)
			if (void* texturing = engine::TexturingOf(parts[i]))
				found[count++] = {id, texturing, nullptr, true, engine::ShowsPicture(parts[i], faceFile)};
		return count;
	}
}

int FindPictures(FoundPicture (&found)[kMostPictures])
{
	return engine::Guarded(-1, [&] {
		if (!engine::PlayerIsInWorld())
			return 0;
		int count = AddRobots(found, 0);
		for (uint32_t id : engine::kBigScreens)
			count = AddBigScreen(id, found, count);
		return count;
	});
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See life_test.h.
#include "life_test.h"

#include "shared/checks.h"

#include <memory>

void TestLife(const RobotKind& kind, const Voices& voices)
{
	const auto scene = std::make_unique<LifeScene>(kind, voices);  // too large for the stack
	const uint32_t holders = scene->picture.Holders();
	const uint32_t holdersOfOther = scene->otherPicture.Holders();

	TestGaze(*scene);
	TestDamage(*scene);
	TestDying(*scene);
	TestNewFace(*scene);
	TestSettingsMenu(*scene);

	made_up_game::AnnounceLoading();
	Tell("the game's picture is held %u times (%u before), the other kind's %u (%u before)", scene->picture.Holders(),
	     holders, scene->otherPicture.Holders(), holdersOfOther);
	Check(scene->AllShowGamePicture() && scene->picture.Holders() == holders &&
	          scene->otherPicture.Holders() == holdersOfOther && made_up_game::TakeFreedObjects() == 0,
	      "loading a save: everything is as it was");
	scene->frames.TellDurations();
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// How each kind of robot looks while it says nothing: usually, now and then, in a fight, when something has made it
// suspicious. The acting (acting/waiting_face.h) chooses from these; the robots that aren't drawn live have finished
// drawings of some of them.
#pragma once

#include "pose.h"

namespace face
{
struct Manners
{
	static constexpr int kPassingMoods = 4;

	Expression calm;
	Expression passing[kPassingMoods];          // now and then, for a moment
	Expression fighting;
	Expression passingInFight[kPassingMoods];
	Expression suspicious;                      // his eyes look around in it
	int eyesAfterSmile;                         // when a line ended with a smile
	bool broken;                                // his picture slips all the time, and more when he makes a noise
	bool dreams;                                // takes turns between `calm` and `dreaming`, a few seconds each
	Expression dreaming;
};

extern const Manners kFriendly;  // Victor and Jane
extern const Manners kHostess;   // Marilyn
extern const Manners kOfficial;  // the policeman
extern const Manners kSoldier;
extern const Manners kYesMan;
extern const Manners kNeurotic;  // Muggy
extern const Manners kBroken;    // the damaged robots of Old World Blues
}

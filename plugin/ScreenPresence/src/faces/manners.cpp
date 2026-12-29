// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See manners.h. An expression is written as: mouth, eyes, the left brow (how far up, how far turned), the right brow.
// For the policeman and the soldier the first pair is what they wear on their heads, the second both brows.
//
// Eyes and pupils have the same size in every mood, because a change of that is noticed at once. Moods differ in what
// lids, brows and mouth do.
#include "manners.h"

namespace face
{
namespace
{
	constexpr int kClosed = kMouthClosed;           // lips shut, with a smile
	constexpr int kSerious = kGrim + kMouthClosed;  // and without
	constexpr Brows kLevel = {{0, 0}, {0, 0}};      // the brows as the game's own picture has them
}

const Manners kFriendly = {
	{kClosed, kEyesOpen, kLevel},  // calm
	{  // passing: now and then
		{kClosed, kEyesOpen, {{4, 0}, {4, 0}}},
		{kClosed, kEyesHappy, {{7, 0}, {7, 0}}},
		{kClosed, kEyesLazy, {{3, 0}, {8, 1}}},
		{kClosed, kEyesOpen, {{-3, 0}, {10, 1}}},
	},
	{kSerious, kEyesStern, {{-5, 1}, {-5, 1}}},  // in a fight
	{  // passing, in a fight
		{kSerious, kEyesStern, {{-8, 2}, {-8, 2}}},
		{kSerious, kEyesLazy, {{-7, 1}, {7, 1}}},
		{kSerious, kEyesOpen, {{-3, 1}, {-3, 1}}},
		{kSerious, kEyesStern, {{-7, 2}, {0, 1}}},
	},
	{kSerious, kEyesLazy, {{-6, 1}, {6, 1}}},  // suspicious
	kEyesHappy,  // his eyes after a line that ended with a smile
	false,  // broken
	false,  // dreams
	{},  // dreaming
};

// She waits with the pursed lips of her picture in the game. Now and then her thoughts show, and they are dry ones.
const Manners kHostess = {
	{kMouthSmall, kEyesOpen, kLevel},  // calm
	{  // passing: now and then
		{kMouthSmall, kEyesLazy, {{12, -1}, {0, 0}}},
		{kMouthTeeth, kEyesHappy, {{5, -1}, {5, -1}}},
		{kMouthSmall, kEyesLazy, {{12, -1}, {0, 0}}},
		{kSerious, kEyesLazy, {{15, 0}, {-4, 1}}},
	},
	{kSerious, kEyesStern, {{-4, 1}, {-4, 1}}},  // in a fight
	{  // passing, in a fight
		{kSerious, kEyesStern, {{-6, 2}, {-5, 2}}},
		{kSerious, kEyesLazy, {{8, 0}, {-5, 1}}},
		{kSerious, kEyesOpen, {{-2, 1}, {-2, 1}}},
		{kSerious, kEyesStern, {{-6, 2}, {-5, 2}}},
	},
	{kSerious, kEyesLazy, {{6, 0}, {-5, 1}}},  // suspicious
	kEyesHappy,  // his eyes after a line that ended with a smile
	false,  // broken
	false,  // dreams
	{},  // dreaming
};

const Manners kOfficial = {
	{kSerious, kEyesOpen, kLevel},  // calm
	{  // passing: now and then
		{kSerious, kEyesLazy, {{-1, 0}, {0, 0}}},
		{kSerious, kEyesOpen, {{5, 0}, {8, 0}}},
		{kSerious, kEyesStern, {{-2, 0}, {0, 0}}},
		{kSerious, kEyesLazy, {{1, 1}, {0, 0}}},
	},
	{kSerious, kEyesStern, {{-4, 0}, {-12, 2}}},  // in a fight
	{  // passing, in a fight
		{kSerious, kEyesStern, {{-6, 0}, {-14, 2}}},
		{kSerious, kEyesLazy, {{-3, 1}, {-6, 1}}},
		{kSerious, kEyesOpen, {{-3, 0}, {0, 0}}},
		{kSerious, kEyesStern, {{-3, -1}, {-10, 2}}},
	},
	{kSerious, kEyesLazy, {{-3, 0}, {-6, 1}}},  // suspicious
	kEyesOpen,  // his eyes after a line that ended with a smile
	false,  // broken
	false,  // dreams
	{},  // dreaming
};

// Brows that aren't turned have a scowl: that is his usual look.
const Manners kSoldier = {
	{kSerious, kEyesOpen, kLevel},  // calm
	{  // passing: now and then
		{kSerious, kEyesLazy, {{-1, 0}, {0, 0}}},
		{kSerious, kEyesOpen, {{4, 0}, {5, -1}}},
		{kSerious, kEyesStern, {{-2, 0}, {-2, 0}}},
		{kSerious, kEyesLazy, {{1, 1}, {2, 0}}},
	},
	{kSerious, kEyesStern, {{-3, 0}, {-5, 2}}},  // in a fight
	{  // passing, in a fight
		{kSerious, kEyesStern, {{-5, 0}, {-6, 2}}},
		{kSerious, kEyesLazy, {{-3, 1}, {-3, 1}}},
		{kSerious, kEyesOpen, {{-2, 0}, {-1, 0}}},
		{kSerious, kEyesStern, {{-3, -1}, {-4, 2}}},
	},
	{kSerious, kEyesLazy, {{-3, 0}, {-3, 1}}},  // suspicious
	kEyesOpen,  // his eyes after a line that ended with a smile
	false,  // broken
	false,  // dreams
	{},  // dreaming
};

// He waits with the wide open grin of his picture in the game, and shuts it only to blink (see WaitingFace). In a fight
// he still grins, but he doesn't like it.
const Manners kYesMan = {
	{kMouthBig, kEyesOpen, kLevel},  // calm
	{  // passing: now and then
		{kClosed, kEyesHappy, {{9, 0}, {9, 0}}},
		{kMouthEe, kEyesOpen, {{5, 0}, {5, 0}}},
		{kClosed, kEyesLazy, {{9, 0}, {9, 0}}},
		{kClosed, kEyesOpen, {{1, 0}, {15, 0}}},
	},
	{kMouthTeeth, kEyesWide, {{4, -2}, {4, -2}}},  // in a fight
	{  // passing, in a fight
		{kMouthTeeth, kEyesLeft, {{4, -2}, {4, -2}}},
		{kMouthEe, kEyesWide, {{9, -2}, {9, -2}}},
		{kMouthTeeth, kEyesRight, {{4, -2}, {4, -2}}},
		{kClosed, kEyesWide, {{4, -2}, {4, -2}}},
	},
	{kMouthTeeth, kEyesLazy, {{-2, 1}, {6, 0}}},  // suspicious
	kEyesHappy,  // his eyes after a line that ended with a smile
	false,  // broken
	false,  // dreams
	{},  // dreaming
};

// He is on edge and looks around for mugs. In between he has the pose of his picture in the game: a wide grin, and eyes
// that look up.
const Manners kNeurotic = {
	{kClosed, kEyesOpen, kLevel},  // calm
	{  // passing: now and then
		{kSerious, kEyesLeft, {{4, -1}, {4, -1}}},
		{kSerious, kEyesRight, {{4, -1}, {4, -1}}},
		{kClosed, kEyesUp, {{6, 0}, {6, 0}}},
		{kSerious, kEyesWide, {{10, -2}, {10, -2}}},
	},
	{kSerious, kEyesStern, {{-4, 2}, {-4, 2}}},  // in a fight
	{  // passing, in a fight
		{kSerious, kEyesWide, {{8, -2}, {8, -2}}},
		{kSerious, kEyesStern, {{-6, 2}, {-6, 2}}},
		{kSerious, kEyesLeft, {{2, -2}, {2, -2}}},
		{kSerious, kEyesRight, {{2, -2}, {2, -2}}},
	},
	{kSerious, kEyesLazy, {{-4, 1}, {-4, 1}}},  // suspicious
	kEyesHappy,  // his eyes after a line that ended with a smile
	false,  // broken
	true,  // dreams
	{kMouthBig, kEyesUp, kLevel},  // dreaming
};

const Manners kBroken = {
	{kClosed, kEyesOpen, kLevel},  // calm
	{  // passing: now and then
		{kClosed, kEyesLeft, kLevel},
		{kClosed, kEyesRight, kLevel},
		{kClosed, kEyesStern, kLevel},
		{kClosed, kEyesWide, kLevel},
	},
	{kClosed, kEyesStern, kLevel},  // in a fight
	{  // passing, in a fight
		{kClosed, kEyesWide, kLevel},
		{kClosed, kEyesStern, kLevel},
		{kClosed, kEyesLeft, kLevel},
		{kClosed, kEyesRight, kLevel},
	},
	{kSerious, kEyesLazy, {{-6, 1}, {6, 1}}},  // suspicious
	kEyesOpen,  // his eyes after a line that ended with a smile
	true,  // broken
	false,  // dreams
	{},  // dreaming
};
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The crackling of screens among the sounds that the game is playing: the robots' idle movements have it where they let
// the picture roll. As long as those rolls aren't to be seen (effects/picture_rolls.h), they aren't to be heard either;
// the others get as loud as the settings say.
#pragma once

#include "../engine/voices.h"

#include <cstdint>
#include <vector>

class CrackleWatcher
{
public:
	// Every frame, after g_pictureRolls.
	void Frame(double now);

private:
	engine::VoiceReader sounds_{"\\robotsecuritron\\screenglitch\\"};
	std::vector<uint32_t> known_;  // those of the last frame
};

extern CrackleWatcher g_crackleWatcher;

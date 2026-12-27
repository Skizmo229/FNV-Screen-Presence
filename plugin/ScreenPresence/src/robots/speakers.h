// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Which robot of a group says what. The game plays the voices of all robots of a kind, and of others who use the same
// voice folder; each voice has to go to one robot, or several would move their lips to it.
#pragma once

#include "../engine/voices.h"
#include "grouped_robot.h"

#include <cstdint>
#include <vector>

namespace face
{
	struct FaceFile;
}

// A line that has just begun.
struct NewLine
{
	uint32_t robot;           // who says it
	const char* voiceFile;    // its name, in the voices that were asked about
};

class Speakers
{
public:
	// Forgets the voices. Those that are there the next time aren't new.
	void Reset();

	// The voices of this frame: writes into each of them which robot says it, 0 if it isn't one of this group. Returns
	// the lines that robots of this group begin to say.
	std::vector<NewLine> Find(const face::FaceFile& face, GroupedRobots& robots, engine::Voice* voices, int count);

private:
	bool IsKnown(uint32_t key) const;

	std::vector<uint32_t> knownKeys_;  // the voices of the last frame
	bool isFirstTime_ = true;
};

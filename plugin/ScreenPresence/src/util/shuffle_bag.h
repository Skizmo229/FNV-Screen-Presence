// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Chooses among a few things in a random order in which all come before one comes again, and never the same twice in a
// row: for sounds, glitches and movements, where a repetition is noticed at once.
#pragma once

#include <cstdint>
#include <vector>

class ShuffleBag
{
public:
	static constexpr int kMostThings = 32;

	// Draws one of the things whose bit is set in choices (the lowest bit is thing 0); -1 if there is none. The choices
	// may be others each time.
	int Draw(uint32_t choices);

private:
	void Fill(uint32_t choices);

	std::vector<int> left_;  // the next one is the last
	int last_ = -1;          // what was drawn last
};

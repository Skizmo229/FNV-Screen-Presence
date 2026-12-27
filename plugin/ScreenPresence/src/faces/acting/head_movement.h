// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Where his head is. In a line it follows the drawings of that exactly, because their movements are worked out to the
// voice. When he starts, stops or is cut off it goes to its new place softly, and it always sways a little.
#pragma once

#include "../pose.h"

namespace face
{
class HeadMovement
{
public:
	// The next place is a new one: he goes there softly from where he is.
	void StartSoftly() { startsSoftly_ = true; }

	// His head jerks that far; it comes back by itself.
	void Jerk(const Head& by);

	// Where his head is in the next drawing. wanted: where it should be.
	Head Next(const Head& wanted, double time);

private:
	Head place_;    // without the swaying
	Head missing_;  // how far that is from where it should be
	bool startsSoftly_ = false;
};
}

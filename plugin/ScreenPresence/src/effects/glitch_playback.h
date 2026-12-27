// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The random glitches of one robot that are seen on its glass while they last: its picture rolls, or its light drops.
// When one begins is up to random_glitches.h, what it looks like to glitch_shapes.h, and how strong it is and how long
// it takes to the settings ScreenGlitchStrength and ScreenGlitchLength. All times are in seconds.
#pragma once

#include "../engine/picture_place.h"
#include "../util/shuffle_bag.h"

class GlitchPlayback
{
public:
	// The picture begins to roll, in the next of the shapes, up or down.
	void StartRoll(double now);

	// The light begins to drop, in the next of the shapes.
	void StartLightDrop(double now);

	// Nothing runs any more.
	void Stop();

	// How the picture lies now; at rest if it doesn't roll.
	engine::Placement PlacementAt(double now) const;

	// How much of the light is there now, 0 to 1.
	float LightAt(double now) const;

private:
	static constexpr double kLongAgo = -99;

	ShuffleBag rollShapes_;
	ShuffleBag lightShapes_;
	int rollShape_ = 0;
	int lightShape_ = 0;
	double rollBegan_ = kLongAgo;
	double lightBegan_ = kLongAgo;
	float rollDirection_ = 1;  // -1: the other way round
};

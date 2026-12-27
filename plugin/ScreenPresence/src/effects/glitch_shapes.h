// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What a glitch on the glass looks like from its beginning to its end: how a picture rolls, and how its light drops.
// Both are in the manner of the game's own idle animations. There are three shapes of each, so that it isn't always
// the same.
#pragma once

#include "../engine/picture_place.h"

constexpr int kGlitchShapes = 3;

// How a picture lies on its glass so many seconds after it has begun to roll in this shape (0 to kGlitchShapes - 1).
// False, and nothing is written, if it hasn't begun or is over.
bool RollAt(int shape, double seconds, engine::Placement& placement);

// How much of the light is missing so many seconds after it has begun to drop in this shape: 0 to 1.
float MissingLightAt(int shape, double seconds);

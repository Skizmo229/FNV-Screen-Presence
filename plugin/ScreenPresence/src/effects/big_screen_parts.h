// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Finds the objects of the game that say how the parts of the big screens look, on every big screen that is here: Mr.
// House's and Yes Man's, in the penthouse and elsewhere.
#pragma once

#include "../engine/game_data.h"

constexpr int kMostBigScreenParts = 32;

// What to look for on a part: engine::MaterialOf or engine::TexturingOf.
using PropertyOfPart = void* (*)(const void* part);

// Lists that property of all parts whose names begin like one of these. Returns how many there are; negative if the
// game's memory couldn't be read, which says nothing about what is there.
int FindOnBigScreens(engine::NameList names, PropertyOfPart propertyOf, void* (&found)[kMostBigScreenParts]);

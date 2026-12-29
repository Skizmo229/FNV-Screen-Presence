// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Parts that hang from a hook and swing: earrings, Marilyn's hair, and the chin straps of the soldier's helmet.
#pragma once

#include "../geometry.h"
#include "sprite_painting.h"

namespace face
{
struct Earring
{
	Sprite sprite;
	Point hook{};  // where it hangs
};

// An end of her hair, or her curl.
struct SwingingHair
{
	Sprite sprite;
	Point hook{};  // it turns around this
};

struct ChinStrap
{
	Sprite sprite;
	Point hook{};                      // in the drawing of the strap
	Point hookOnHelmet[kBrowTurns]{};  // where that is for each turn of the helmet
};

// How far they may swing out to a side, in points: the canvas has to have room for it.
constexpr int kEarringReach = 34;
constexpr int kStrapReach = 66;
constexpr int kHairReach = 12;  // also up and down

// Lays an earring over the canvas, turned around its hook.
void LayEarring(Canvas& canvas, const Earring& earring, double degrees);

// Lays a part of her hair over the canvas, turned around its hook.
void LayHair(Canvas& canvas, const SwingingHair& hair, double degrees);

// Lays a strap over the canvas, turned around its hook, which goes along with the helmet. helmetTurn: 0 to
// kBrowTurns - 1; helmetUp: how far up the helmet is.
void LayStrap(Canvas& canvas, const ChinStrap& strap, double degrees, int helmetTurn, int helmetUp);
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Distances and times that several files of this folder have in common. 70 units are a metre.
#pragma once

// From further away the screen of a robot is only a few dots: the game's own picture is good enough.
constexpr float kFarthestFace = 4500;

// So many robots near the player are looked at.
constexpr int kMostRobots = 64;

// The player may turn back at once: so long after the last robot is out of reach its drawings are still kept.
constexpr double kKeptAfterLeavingSeconds = 3;

// The time of something that has never happened: before all times of util/clock.h.
constexpr double kLongAgo = -99;

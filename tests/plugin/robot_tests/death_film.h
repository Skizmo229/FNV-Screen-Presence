// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Films for people to look at, not a test: a robot in a fight dies three times, from a shot, from a very hard hit, and
// with something to say. What its screen shows, with 50 pictures a second, begins 1 s before that:
// death_by_shot.mp4, death_by_hard_hit.mp4 and death_with_last_words.mp4.
#pragma once

#include "robot_kinds.h"

void FilmDeaths(const RobotKind& kind, const Voices& voices);

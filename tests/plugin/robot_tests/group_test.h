// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Many robots with the same face: each gets a picture of its own, blinks in its own time, and talks when it has a line;
// they fight, die, get other faces, come and go. In the end the game has everything back.
#pragma once

#include "robot_kinds.h"

void TestGroup(const RobotKind& kind, const Voices& voices);

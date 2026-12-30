// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What weapons do to the screens themselves: the glass cracks when the screen is hit, and a pulse weapon leaves only
// snow for a while. Robots that are drawn live and those that share finished drawings do the same.
#pragma once

#include "robot_kinds.h"

void TestScreenDamage(const RobotKind& kind, const Voices& voices);

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// A face that belongs to one robot, from the first look at it to the last: it waits, talks in step with its voice, also
// after a pause, turns red in a fight, and in the end the game has its own picture back.
#pragma once

#include "robot_kinds.h"
#include "solo_face_scene.h"

void TestSoloFace(const SoloRobot& who, const Voices& voices);

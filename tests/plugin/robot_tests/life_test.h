// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What a robot lives through, seen on its screen: the player walks around it, something makes it suspicious, it is hit
// and dies, a script gives it another face, and its owner changes the settings. All of it happens to the same robots,
// one after the other, in this order. A robot that is drawn live and one that shares finished drawings do the same.
#pragma once

#include "life_scene.h"

void TestLife(const RobotKind& kind, const Voices& voices);

// The parts of it. Each leaves the robots alive, calm and with their own face.
void TestGaze(LifeScene& scene);          // gaze_test.cpp
void TestDamage(LifeScene& scene);        // damage_test.cpp
void TestDying(LifeScene& scene);         // dying_test.cpp
void TestNewFace(LifeScene& scene);       // new_face_test.cpp
void TestSettingsMenu(LifeScene& scene);  // settings_menu_test.cpp

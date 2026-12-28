// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Every setting of the effects on its own: what the menu says about it is what happens on the screens, on the robot
// that is drawn live and on those that share finished drawings.
#pragma once

#include "life_scene.h"

void TestEffects(const RobotKind& kind, const Voices& voices);

// The parts of it. Each leaves the settings as they were.
void TestBrokenGlitches(LifeScene& scene);   // effects_test.cpp
void TestGlassSettings(LifeScene& scene);    // glass_settings_test.cpp
void TestHitSettings(LifeScene& scene);      // hit_settings_test.cpp
void TestStateSettings(LifeScene& scene);    // state_settings_test.cpp
void TestScreenColours(LifeScene& scene);    // screen_colours_test.cpp
void TestUsualSettings();                    // usual_settings_test.cpp

// A setting has been changed in the menu: the drawings are made anew where that is necessary.
void ApplySetting(LifeScene& scene, const wchar_t* setting);

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The whole plugin in one place: every screen and every kind of robot it cares for, and what happens in every frame.
// plugin_main.cpp calls these functions when xNVSE says so. Everything here runs on the game's own thread. To find the
// way through the plugin, begin with RunFrame(); docs/ARCHITECTURE.md is the map.
#pragma once

#include "nvse/nvse_plugin_api.h"
#include "robots/robot_group.h"
#include "robots/solo_face.h"
#include "screens/house_screen.h"
#include "screens/screen_keeper.h"
#include "screens/security_cameras.h"
#include "screens/video_screen.h"
#include "settings/settings_menu.h"

// Reads the settings, and makes the menu in the game show them. Before the game has loaded its data.
void StartScreenPresence();

// Everything that is done once per frame. The tests call it as the game does.
void RunFrame();

// A message of xNVSE: a frame has begun, the game's data is loaded, a game is about to be loaded or left.
void HandleMessage(NVSEMessagingInterface::Message* message);

// Robots that are one of a kind: each has a face of its own.
extern SoloFace& g_victor;
extern SoloFace& g_jane;
extern SoloFace& g_marilyn;
extern SoloFace& g_yesMan;
extern SoloFace& g_yesManScreen;

// Robots of which there are many.
extern RobotGroup& g_police;
extern RobotGroup& g_army;
extern RobotGroup& g_muggy;
extern RobotGroup& g_berserk;
extern RobotGroup& g_noSignal;

// Mr. House: his big screen, his robot and the screens at Hoover Dam.
extern HouseScreen& g_houseScreen;
extern VideoScreen& g_houseAtDam;
extern VideoScreen& g_houseOnDamScreens;
extern const VideoScreenInfo kHouseAtDam;  // for a test that makes his robot a second time

// Watch over the big screens, on which the game sometimes hides the face.
extern ScreenKeeper g_houseKeeper;
extern ScreenKeeper g_yesManKeeper;

extern SecurityCameras& g_securityCameras;
extern SettingsMenu g_settingsMenu;

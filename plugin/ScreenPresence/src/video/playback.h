// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What every screen that shows videos needs before it can play one.
#pragma once

#include "clip_player.h"

#include <functional>

// Starts Windows' video decoding, once. False if that isn't possible (a Windows without its media features).
bool StartMediaFoundation();

// Hands the settings to a player. screen: gives the object of the game on which its picture is seen now, or null; the
// crackle that comes with a glitch is played there.
void UseSettings(ClipPlayer& player, std::function<void*()> screen);

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Keeps Mr. House, or Yes Man once he is in the mainframe, visible on his big screens.
//
// Such a screen has three pictures on top of each other: Mr. House's, Yes Man's and "Connection Lost". The game's
// animations show one and hide the others, and the one that runs when nothing else does shows "Connection Lost". So the
// face is only there while one of its own idles runs. Sometimes the game doesn't start one again, for example after a
// conversation has been broken off, or when the player comes back: then he would talk behind "Connection Lost".
//
// A ScreenKeeper watches one of the faces. When it is hidden although its screen is on, it asks the game which idle
// belongs there now, as the script command PickIdle does, and starts the face's own again if it is one of its. So when
// Mr. House is dead, or an enemy, his screen stays as the game wants it.
#pragma once

#include "../engine/game_data.h"

#include <cstdint>

// A face to be watched.
struct ScreenKeeperInfo
{
	const char* name;        // for the log
	const char* file;        // its picture on the screens
	engine::IdList screens;
	const bool* isOn;        // the setting that switches it on
	uint32_t waitingIdle;    // its idle that goes on without an end
	uint32_t talkingIdles[2];
};

class ScreenKeeper
{
public:
	// info: has to stay as long as this object.
	explicit ScreenKeeper(const ScreenKeeperInfo& info) : info_(info) {}

	// Once per frame; now in seconds.
	void Frame(double now, bool gamePaused);

private:
	void NoticeVisible(double now, bool isOnScreen);
	bool IsItsOwn(uint32_t idle) const;
	void LeaveHidden(void* screen, uint32_t wantedIdle, double now);
	void StartIdle(void* screen, uint32_t wantedIdle, double now);

	const ScreenKeeperInfo& info_;
	double lookAt_ = 0;
	double hiddenSince_ = 0;      // 0 = it isn't hidden
	double tryAt_ = 0;            // not before that
	int tries_ = 0;               // since it has been hidden
	bool isMeantHidden_ = false;  // the game wants it so, and the log says so already
};

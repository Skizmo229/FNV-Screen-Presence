// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Decides what the security cameras' screens show: which camera is on which screen, where it looks, when two screens
// change to each other's camera, and when one loses its signal. Nothing is drawn here (camera_painter.h does that), and
// nothing of the game is touched. All times are in seconds since the wall was made.
#pragma once

#include "camera_painter.h"
#include "screen_places.h"

#include <array>

// What the settings say about the cameras.
struct CameraSettings
{
	bool pans = true;           // the cameras turn from side to side
	double noise = 1;           // how strong grain and flicker are; 1 = as usual
	int switchEverySeconds = 0;  // so often, on average, a screen changes to another camera; 0 = never
	int lostEverySeconds = 0;   // and loses its signal for a moment
};

class CameraWall
{
public:
	explicit CameraWall(const CameraSettings& settings);

	// Moves on to that time. Changed settings count from then on.
	void Update(double now, const CameraSettings& settings);

	// What this screen (0 to kCameraScreens - 1) shows then.
	CameraShot ShotOf(int screen, double now) const;

private:
	static constexpr double kLongAgo = -99;

	struct Screen
	{
		int view = 0;
		int viewBefore = 0;
		double switchedAt = kLongAgo;  // from the one to the other
		double lostAt = kLongAgo;      // when it has lost its signal,
		double lostSeconds = 0;        // and for how long
		double turnStart = 0;          // where the camera was in its turn at the time 0, as a share of a whole one
		double turnSeconds = 0;        // how long it takes to turn to both sides and back
		double seed = 0;
	};

	// Something that happens again and again, but not regularly.
	struct Recurring
	{
		int everySeconds = 0;  // on average; 0 = never
		double nextAt = 0;

		void SetInterval(int seconds, double now);
		bool IsDue(double now) const { return everySeconds && now >= nextAt; }
		void PlanNext(double now);
	};

	void SwitchCameras(double now);
	void ShowFreeView(int screen, double now);
	void Show(int view, int screen, double now);
	bool IsOnVisibleScreen(int view) const;
	void LoseSignal(double now);

	CameraSettings settings_;
	std::array<Screen, kCameraScreens> screens_;
	Recurring switching_;
	Recurring losing_;
	unsigned turn_ = 0;  // odd: a small screen is the next one that changes; even: a large one
};

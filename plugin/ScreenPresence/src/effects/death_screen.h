// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The last look on a robot's screen.
//
// When a Securitron dies, the game's own death animation lets the glass flash up and pulls it back into the casing,
// all within a third of a second. That would hide what this mod shows then: the robot flinches, shuts its eyes, and
// the picture goes out as on an old television. So from the moment it dies, the bone that the glass hangs on and the
// light of the glass are taken from the animation, and the glass stays where it was and as bright as it was. When the
// robot is alive again, is gone, or a game is loaded, the game has both back. With DeathScreen=0 nothing is touched.
#pragma once

#include "../engine/controller_stand_in.h"
#include "look_timer.h"
#include "stand_in_pool.h"

#include <cstddef>
#include <cstdint>

class DeathScreen
{
public:
	// A robot has just died: its glass stays as it is from now on. now: in seconds; kind: what sort of robot it is, for
	// the log.
	void Keep(uint32_t robot, void* ref, double now, const char* kind);

	// Every frame, before the game moves its animations on.
	void Frame(double now);

	// The game has all of them back.
	void Leave();

	// Whether the glass of this robot is kept.
	bool Keeps(uint32_t robot) const;

private:
	struct KeptGlass
	{
		uint32_t robot = 0;
		void* ref = nullptr;
		void* glass = nullptr;
		double diedAt = 0;
		engine::BoneStandIn bone;  // the one that the glass hangs on
		engine::LightStandIn light;
		engine::BonePlace place = {};
		engine::Light brightness = {};
	};

	static bool Take(KeptGlass& kept);
	static void TakeBone(KeptGlass& kept);
	static void TakeLight(KeptGlass& kept);
	static void HoldStill(KeptGlass& kept);
	static bool IsStillDead(const KeptGlass& kept, double now);
	void Drop(size_t index);

	StandInPool<KeptGlass> kept_;
	LookTimer lookTimer_;
};

extern DeathScreen g_deathScreen;

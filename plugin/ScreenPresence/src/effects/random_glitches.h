// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The random glitches of the robots' screens: every 16 to 24 seconds (the settings GlitchFrom and GlitchTo) one of
// three things happens to each robot's picture. It slips, it rolls, or its light drops. Each of them comes once before
// one comes again, and no two robots have one in the same moment.
//
// Nothing is drawn here. This only says which glitch comes when, and plays its crackle. The faces draw the slip
// (faces/acting), PictureRolls does the other two. All times are in seconds.
#pragma once

#include "../util/shuffle_bag.h"

#include <cstdint>
#include <memory>
#include <vector>

class RandomGlitches
{
public:
	enum Glitch
	{
		kNone = -1,
		kSlip,
		kRoll,
		kLightDrop,
	};

	// For a robot whose face the plugin draws, again and again: whether its picture shall slip now. Says so only once.
	bool ShouldSlip(uint32_t robot, double now);

	// For a robot whose picture can roll on its glass, in every frame: what of that begins now, if anything. hasLight:
	// its light can drop, too.
	Glitch StartOnGlass(uint32_t robot, double now, bool hasLight);

	// Something else happens to that robot's picture, such as a hit: its next glitch comes a little later.
	void Postpone(uint32_t robot, double now);

	// Forgets all robots.
	void Leave() { robots_.clear(); }

private:
	static constexpr double kLongAgo = -99;

	struct Robot
	{
		uint32_t id;
		double askedAt;             // when somebody last asked for it
		double nextAt = 0;          // when its next glitch comes; 0 = that isn't planned
		double drawnAt = kLongAgo;    // when ShouldSlip was last called for it
		double onGlassAt = kLongAgo;  // and StartOnGlass
		double slipAt = kLongAgo;
		bool slipIsDue = false;     // and hasn't been told yet
		ShuffleBag bag;
	};

	Robot& Find(uint32_t id, double now);
	void ForgetOld(double now);
	void NoticeSettings();
	double Plan(const Robot& robot, double from, double to) const;
	double DistanceToOthers(const Robot& robot, double moment) const;
	Glitch TakeTurn(Robot& robot, double now, uint32_t possible);
	static uint32_t Allowed();

	std::vector<std::unique_ptr<Robot>> robots_;
	double forgetAt_ = 0;
	int plannedFrom_ = 0;  // the settings with which the next glitches are planned
	int plannedTo_ = 0;
};

extern RandomGlitches g_randomGlitches;

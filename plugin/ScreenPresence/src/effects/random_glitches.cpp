// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See random_glitches.h.
#include "random_glitches.h"

#include "../engine/references.h"
#include "../settings/config.h"
#include "../util/log.h"
#include "../util/random.h"
#include "sound_effects.h"

#include <algorithm>
#include <cmath>

namespace
{
	constexpr double kStillDrawn = 0.5;     // a face that was drawn so short a time ago is drawn by the plugin
	constexpr double kStillOnGlass = 1;     // and so long PictureRolls has the turns of a robot, after it last asked
	constexpr double kSlipExpires = 1;      // a slip that nobody has asked for by then doesn't come any more
	constexpr double kPostponedBy = 2;      // at least so long after a hit
	constexpr double kFirstTurnFrom = 0.15;  // when a robot's first one comes, at least: a share of the longest time

	constexpr double kApart = 1.5;  // so far from those of the other robots a glitch should be,
	constexpr int kMostTries = 40;  // but with many robots there isn't always such a moment
	constexpr double kFarApart = 99;

	constexpr double kForgetEvery = 10;
	constexpr double kForgetAfter = 60;    // a robot nobody has asked for since then
	constexpr double kClockSetBack = 20;  // the next time is further away than that: only in tests

	uint32_t Bit(RandomGlitches::Glitch glitch)
	{
		return 1u << glitch;
	}

	const char* Describe(RandomGlitches::Glitch glitch)
	{
		switch (glitch)
		{
		case RandomGlitches::kSlip:
			return "picture slips";
		case RandomGlitches::kRoll:
			return "picture rolls";
		default:
			return "light drops";
		}
	}

	// The settings may be the wrong way round.
	int ShortestPause()
	{
		return std::min(g_config.glitchFrom, g_config.glitchTo);
	}

	int LongestPause()
	{
		return std::max(g_config.glitchFrom, g_config.glitchTo);
	}
}

RandomGlitches g_randomGlitches;

bool RandomGlitches::ShouldSlip(uint32_t id, double now)
{
	Robot& robot = Find(id, now);
	robot.drawnAt = now;
	if (now - robot.onGlassAt > kStillOnGlass)
		TakeTurn(robot, now, 0);
	const bool slips = robot.slipIsDue && now - robot.slipAt < kSlipExpires;
	robot.slipIsDue = false;
	return slips;
}

RandomGlitches::Glitch RandomGlitches::StartOnGlass(uint32_t id, double now, bool hasLight)
{
	Robot& robot = Find(id, now);
	robot.onGlassAt = now;
	const Glitch glitch = TakeTurn(robot, now, Bit(kRoll) | (hasLight ? Bit(kLightDrop) : 0));
	return glitch == kSlip ? kNone : glitch;  // that one is for ShouldSlip
}

void RandomGlitches::Postpone(uint32_t id, double now)
{
	Robot& robot = Find(id, now);
	robot.nextAt = std::max(robot.nextAt, now + kPostponedBy);
}

// What is known of this robot, new if nothing is.
RandomGlitches::Robot& RandomGlitches::Find(uint32_t id, double now)
{
	ForgetOld(now);
	for (const auto& robot : robots_)
	{
		if (robot->id != id)
			continue;
		robot->askedAt = now;
		return *robot;
	}
	robots_.emplace_back(new Robot{id, now});
	return *robots_.back();
}

void RandomGlitches::ForgetOld(double now)
{
	if (now < forgetAt_ && now >= forgetAt_ - kClockSetBack)
		return;
	forgetAt_ = now + kForgetEvery;
	const auto isOld = [now](const auto& robot) {
		return now - robot->askedAt > kForgetAfter || now < robot->askedAt;
	};
	robots_.erase(std::remove_if(robots_.begin(), robots_.end(), isOld), robots_.end());
}

// If the times have been changed in the menu, that counts at once: everything is planned anew.
void RandomGlitches::NoticeSettings()
{
	if (plannedFrom_ == g_config.glitchFrom && plannedTo_ == g_config.glitchTo)
		return;
	plannedFrom_ = g_config.glitchFrom;
	plannedTo_ = g_config.glitchTo;
	for (const auto& robot : robots_)
		robot->nextAt = 0;
}

// How far a moment is from the next glitch of any other robot.
double RandomGlitches::DistanceToOthers(const Robot& robot, double moment) const
{
	double least = kFarApart;
	for (const auto& other : robots_)
		if (other.get() != &robot && other->nextAt)
			least = std::min(least, fabs(other->nextAt - moment));
	return least;
}

// A moment between those two for this robot's next glitch, if possible not together with another robot's.
double RandomGlitches::Plan(const Robot& robot, double from, double to) const
{
	double best = from;
	double bestDistance = -1;
	for (int i = 0; i < kMostTries && bestDistance < kApart; ++i)
	{
		const double moment = RandomBetween(from, to);
		const double distance = DistanceToOthers(robot, moment);
		if (distance > bestDistance)
		{
			best = moment;
			bestDistance = distance;
		}
	}
	return best;
}

// The glitches that the settings allow, one bit for each.
uint32_t RandomGlitches::Allowed()
{
	if (!g_config.screenGlitches)
		return 0;
	return (g_config.glitchSlips ? Bit(kSlip) : 0) | (g_config.glitchRolls ? Bit(kRoll) : 0) |
	       (g_config.glitchLights ? Bit(kLightDrop) : 0);
}

// If it is this robot's turn, begins its next glitch and plans the one after it. possible: what can be done with its
// picture, one bit for each; the slip is added here.
RandomGlitches::Glitch RandomGlitches::TakeTurn(Robot& robot, double now, uint32_t possible)
{
	NoticeSettings();
	if (now - robot.drawnAt < kStillDrawn)
		possible |= Bit(kSlip);
	possible &= Allowed();
	if (!possible)
	{
		robot.nextAt = 0;
		return kNone;
	}
	if (!robot.nextAt)
		robot.nextAt = Plan(robot, now + kFirstTurnFrom * LongestPause(), now + LongestPause());
	if (now < robot.nextAt)
		return kNone;

	const Glitch glitch = static_cast<Glitch>(robot.bag.Draw(possible));
	robot.nextAt = Plan(robot, now + ShortestPause(), now + LongestPause());
	if (glitch == kSlip)
	{
		robot.slipIsDue = true;
		robot.slipAt = now;
	}
	Log("glitch: %08X's %s", robot.id, Describe(glitch));
	if (void* ref = engine::FormById(robot.id))
		sound_effects::PlayCrackle(ref, sound_effects::Crackle::kSoft);
	return glitch;
}

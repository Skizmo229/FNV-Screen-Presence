// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See siren_turn.h. The turns are given out for the police and the army together.
#include "siren_turn.h"

#include "../effects/sound_effects.h"
#include "../engine/references.h"
#include "../settings/config.h"
#include "../util/log.h"
#include "../util/random.h"
#include "../util/shuffle_bag.h"

#include <algorithm>

namespace
{
	constexpr double kNewFightSeconds = 8;      // a fight that goes on after less than that isn't a new one
	constexpr double kSameRobotSeconds = 1.5;
	constexpr double kLongestWaitSeconds = 1.6;  // whoever would have to wait longer stays quiet
	constexpr Range kBetweenChirps = {0.35, 0.8};

	// One of the sirens that the settings allow, 1 to 8: each one once before one comes again.
	int NextSiren()
	{
		static ShuffleBag sirens;
		uint32_t allowed = 0;
		for (char digit : g_config.sirenSounds)
			allowed |= 1u << (digit - '0');
		return sirens.Draw(allowed);
	}
}

void SirenTurn::Notice(bool fights, bool isAlerted, bool canChirp, double now)
{
	const bool isNews = fights ? now - foughtAt_ > kNewFightSeconds : isAlerted && !wasAlerted_;
	if (canChirp && isNews)
		TakeTurn(fights ? "a fight" : "alerted", now);
	if (fights)
		foughtAt_ = now;
	wasAlerted_ = isAlerted;
}

void SirenTurn::TakeTurn(const char* reason, double now)
{
	static double nextTurn = 0;
	const double turn = (std::max)(now, nextTurn);
	if (!g_config.siren || now - lastTurn_ < kSameRobotSeconds || turn > now + kLongestWaitSeconds)
		return;
	nextTurn = turn + RandomBetween(kBetweenChirps);
	chirpsAt_ = turn;
	lastTurn_ = turn;
	reason_ = reason;
}

void SirenTurn::Chirp(const char* kind, uint32_t id, void* ref, bool isDown, double now)
{
	if (!chirpsAt_ || now < chirpsAt_)
		return;
	chirpsAt_ = 0;
	const int which = NextSiren();
	if (isDown || engine::FormById(id) != ref)
		return;
	const bool isPlayed = sound_effects::PlaySiren(ref, which, g_config.sirenVolume);
	Log("%s: %08X %s: siren %d%s", kind, id, reason_, which, isPlayed ? "" : " could not be played");
}

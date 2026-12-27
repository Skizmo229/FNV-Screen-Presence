// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See random.h.
#include "random.h"

std::mt19937& RandomSource()
{
	thread_local std::mt19937 source{std::random_device{}()};
	return source;
}

double RandomBetween(double from, double to)
{
	return std::uniform_real_distribution<double>(from, to)(RandomSource());
}

double RandomBetween(Range range)
{
	return RandomBetween(range.from, range.to);
}

bool Chance(double part)
{
	return RandomBetween(0, 1) < part;
}

size_t RandomIndex(size_t count)
{
	return RandomSource()() % count;
}

uint32_t RandomSeed()
{
	return RandomSource()();
}

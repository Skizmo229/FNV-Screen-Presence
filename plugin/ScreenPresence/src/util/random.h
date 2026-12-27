// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The one source of random numbers of the plugin.
#pragma once

#include <cstddef>
#include <cstdint>
#include <random>

// The generator behind the functions below, for what they don't offer. Every thread has one of its own, so none has to
// wait for another. It starts differently each time; the tests seed it, so that they can repeat what they saw.
std::mt19937& RandomSource();

// The bounds of a random number.
struct Range
{
	double from;
	double to;
};

// A number between from and to; to itself never comes.
double RandomBetween(double from, double to);
double RandomBetween(Range range);

// True in this part of all cases, from 0 to 1.
bool Chance(double part);

// One of the numbers 0 to count - 1.
size_t RandomIndex(size_t count);

// Any number: the seed of something.
uint32_t RandomSeed();

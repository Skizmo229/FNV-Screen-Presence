// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// util/shuffle_bag.h: a random order in which nothing comes twice in a row.
#include "unit_tests.h"

#include "shared/checks.h"
#include "util/shuffle_bag.h"

#include <algorithm>
#include <cstdint>
#include <iterator>

namespace
{
	// Draws several rounds of three things and looks at each round by itself.
	void EachThingOnce()
	{
		constexpr int kThings = 3;
		constexpr int kRounds = 2000;
		constexpr uint32_t kAllThings = (1 << kThings) - 1;
		ShuffleBag bag;
		bool eachOnce = true;
		bool twiceInARow = false;
		int firstOfRound[kThings] = {};
		int last = -1;
		for (int round = 0; round < kRounds; ++round)
		{
			uint32_t seen = 0;
			for (int i = 0; i < kThings; ++i)
			{
				const int thing = bag.Draw(kAllThings);
				firstOfRound[thing] += i == 0;
				twiceInARow = twiceInARow || thing == last;
				seen |= 1u << thing;
				last = thing;
			}
			eachOnce = eachOnce && seen == kAllThings;
		}
		Check(eachOnce, "a shuffle bag: each thing comes once before one comes again");
		Check(!twiceInARow, "a shuffle bag: never the same thing twice in a row");
		// a third of the rounds should begin with each; so far off it isn't by chance
		constexpr double kExpected = static_cast<double>(kRounds) / kThings;
		const auto isFair = [=](int count) { return count > kExpected * 0.8 && count < kExpected * 1.2; };
		Check(std::all_of(std::begin(firstOfRound), std::end(firstOfRound), isFair),
		      "a shuffle bag: every thing comes first about equally often");
	}

	void OtherChoices()
	{
		ShuffleBag bag;
		Check(bag.Draw(0) == -1, "a shuffle bag: -1 if there is nothing to choose from");
		Check(bag.Draw(1u << 31) == 31 && bag.Draw(1u << 31) == 31, "a shuffle bag: the only choice comes every time");
		bag.Draw(0b0111);
		bool onlyChoices = true;
		for (int i = 0; i < 100; ++i)
		{
			const int thing = bag.Draw(0b1010);
			onlyChoices = onlyChoices && (thing == 1 || thing == 3);
		}
		Check(onlyChoices, "a shuffle bag: what isn't among the choices any more doesn't come");
	}
}

void TestShuffleBag()
{
	EachThingOnce();
	OtherChoices();
}

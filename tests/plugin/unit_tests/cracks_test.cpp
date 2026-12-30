// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// glass/cracks.h: how the glass of a screen breaks, on a grey and on a dark picture.
#include "unit_tests.h"

#include "glass/cracks.h"
#include "glass/view_follower.h"
#include "shared/checks.h"

#include <cstdint>
#include <cstdlib>
#include <vector>

namespace
{
	using namespace crt_glass;

	constexpr int kSize = 256;
	constexpr uint8_t kGrey = 90;

	std::vector<uint8_t> Broken(const CrackLook& look, uint8_t grey = kGrey)
	{
		std::vector<uint8_t> picture(static_cast<size_t>(kSize) * kSize * 4, grey);
		if (const auto cracks = SharedCracks(kSize, look))
			cracks->Draw(picture.data());
		return picture;
	}

	// How many points look clearly different from the grey around them. A piece of glass that is only a little lighter
	// doesn't count.
	int CountChanged(const std::vector<uint8_t>& picture, uint8_t grey = kGrey)
	{
		const int clearly = grey / 5;
		int count = 0;
		for (size_t i = 0; i < picture.size(); i += 4)
			count += abs(picture[i] - grey) > clearly;
		return count;
	}

	bool HasWholeFrame(const std::vector<uint8_t>& picture)
	{
		const auto isGrey = [&](int x, int y) { return picture[(static_cast<size_t>(y) * kSize + x) * 4] == kGrey; };
		for (int i = 0; i < kSize; ++i)
			if (!isGrey(i, 0) || !isGrey(i, kSize - 1) || !isGrey(0, i) || !isGrey(kSize - 1, i))
				return false;
		return true;
	}

	void TestStages()
	{
		bool isMoreEachTime = true;
		bool isOnlyOnGlass = true;
		for (int pattern = 0; pattern < kCrackPatterns; ++pattern)
		{
			int before = 0;
			for (int stage = kFirstCracks; stage < kCrackStages; ++stage)
			{
				const std::vector<uint8_t> picture = Broken({stage, pattern});
				const int changed = CountChanged(picture);
				isMoreEachTime &= changed > before + 50;
				isOnlyOnGlass &= HasWholeFrame(picture);
				before = changed;
			}
			if (pattern == 0)
				Tell("the first way to break changes %d of %d points in the end", before, kSize * kSize);
		}
		Check(isMoreEachTime, "every way to break: more of the picture is changed in each stage");
		Check(isOnlyOnGlass, "and nothing outside of the glass");
	}

	void TestFollower()
	{
		ViewFollower follower;
		View view;
		follower.Follow(view, 10);
		follower.Follow(view, 10.1);
		view.cracks = {kFirstCracks, 3};
		const bool isSeen = follower.Follow(view, 10.101);
		Check(isSeen && !follower.Follow(view, 10.102) && follower.Current().cracks == view.cracks,
		      "a crack is drawn at once, and only once");
	}
}

void TestCracks()
{
	Check(!SharedCracks(kSize, {kWholeGlass, 2}) && CountChanged(Broken({})) == 0, "a whole glass has no cracks");
	TestStages();
	Check(Broken({kManyCracks, 1}) == Broken({kManyCracks, 1}) && Broken({kManyCracks, 1}) != Broken({kManyCracks, 2}),
	      "the same cracks look the same each time, others don't");
	constexpr uint8_t kDark = 7;
	Check(CountChanged(Broken({kShattered, 1}, kDark), kDark) > 100, "they are seen on a dark screen, too");
	const CrackLook wholes[] = {{kWholeGlass, 1}, {kWholeGlass, 2}};
	Check(wholes[0] == wholes[1], "one whole glass is like another");
	TestFollower();
	ForgetCracks();
}

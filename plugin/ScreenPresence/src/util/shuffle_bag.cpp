// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See shuffle_bag.h.
#include "shuffle_bag.h"

#include "random.h"

#include <algorithm>
#include <utility>

namespace
{
	bool IsAmong(uint32_t choices, int thing)
	{
		return (choices >> thing & 1) != 0;
	}
}

int ShuffleBag::Draw(uint32_t choices)
{
	const auto isGone = [=](int thing) { return !IsAmong(choices, thing); };
	left_.erase(std::remove_if(left_.begin(), left_.end(), isGone), left_.end());
	if (left_.empty())
		Fill(choices);
	if (left_.empty())
		return -1;
	last_ = left_.back();
	left_.pop_back();
	return last_;
}

// Puts all of them in, in a random order (Fisher-Yates).
void ShuffleBag::Fill(uint32_t choices)
{
	for (int thing = 0; thing < kMostThings; ++thing)
		if (IsAmong(choices, thing))
			left_.push_back(thing);
	for (size_t i = left_.size(); i > 1; --i)
		std::swap(left_[i - 1], left_[RandomIndex(i)]);
	if (left_.size() > 1 && left_.back() == last_)
		std::swap(left_.back(), left_[RandomIndex(left_.size() - 1)]);
}

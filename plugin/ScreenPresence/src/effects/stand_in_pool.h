// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Keeps the objects that stand in for something of the game (engine/controller_stand_in.h, engine/picture_place.h):
// those in use, and those that are free for the next robot or screen. None is ever destroyed while the game runs: if
// the game has copied a controller in the meantime, the copy still writes into it.
#pragma once

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

template <typename Item>
class StandInPool
{
public:
	// A free one, to take something with. It isn't in use before UseFree() is called.
	Item& Free()
	{
		if (free_.empty())
			free_.push_back(std::make_unique<Item>());
		return *free_.back();
	}

	// The one that Free() gave is in use from now on, as the last of them.
	Item& UseFree()
	{
		used_.push_back(std::move(free_.back()));
		free_.pop_back();
		return *used_.back();
	}

	// One in use has given back what it had: it is free again. Those behind it move up by one.
	void SetFree(size_t index)
	{
		free_.push_back(std::move(used_[index]));
		used_.erase(used_.begin() + index);
	}

	// Those in use.
	size_t Count() const { return used_.size(); }
	Item& operator[](size_t index) { return *used_[index]; }
	auto begin() const { return used_.begin(); }
	auto end() const { return used_.end(); }

private:
	std::vector<std::unique_ptr<Item>> used_;
	std::vector<std::unique_ptr<Item>> free_;  // the last one is the next
};

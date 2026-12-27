// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// One of the game's hash tables with 32-bit keys (NiTPtrMap): the forms by their ids, the playing sounds, the objects
// from which sounds come.
#pragma once

#include "engine/hash_map.h"

#include <cstdint>
#include <map>

namespace made_up_game
{
	class HashTable
	{
	public:
		// map: the object of the game that is to be this table.
		explicit HashTable(void* map);
		HashTable(const HashTable&) = delete;
		HashTable& operator=(const HashTable&) = delete;

		void Put(uint32_t key, void* value);
		void Remove(uint32_t key);

	private:
		static constexpr uint32_t kBuckets = 37;  // as many as the game's tables of sounds have

		void Link();

		std::map<uint32_t, engine::MapEntry> entries_;
		engine::MapEntry* buckets_[kBuckets] = {};
	};
}

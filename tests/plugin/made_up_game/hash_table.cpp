// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See hash_table.h.
#include "hash_table.h"

#include <algorithm>

made_up_game::HashTable::HashTable(void* map)
{
	engine::At<uint32_t>(map, engine::kMap_BucketCount) = kBuckets;
	engine::At<engine::MapEntry**>(map, engine::kMap_Buckets) = buckets_;
}

void made_up_game::HashTable::Put(uint32_t key, void* value)
{
	entries_[key] = {nullptr, key, value};
	Link();
}

void made_up_game::HashTable::Remove(uint32_t key)
{
	entries_.erase(key);
	Link();
}

// Hangs all entries into their buckets anew.
void made_up_game::HashTable::Link()
{
	std::fill(buckets_, buckets_ + kBuckets, nullptr);
	for (auto& [key, entry] : entries_)
	{
		engine::MapEntry*& bucket = buckets_[key % kBuckets];
		entry.next = bucket;
		bucket = &entry;
	}
}

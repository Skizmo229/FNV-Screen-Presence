// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Reads the game's hash tables with 32-bit keys (NiTPtrMap): all forms by their id, the playing sounds, the objects
// that sounds come from. Not guarded.
#pragma once

#include "memory.h"

#include <climits>
#include <cstdint>

namespace engine
{
	struct MapEntry
	{
		MapEntry* next;  // in the same bucket
		uint32_t key;
		void* value;
	};

	inline uint32_t BucketCount(const void* map)
	{
		return At<uint32_t>(map, kMap_BucketCount);
	}

	// The first entry of each bucket. Null while nothing has been put into the table.
	inline MapEntry** Buckets(const void* map)
	{
		return At<MapEntry**>(map, kMap_Buckets);
	}

	// The value with that key; null if there is none among so many entries of its bucket. A limit is for tables that
	// another thread may change at the same time.
	inline void* FindInMap(const void* map, uint32_t key, int mostEntries = INT_MAX)
	{
		const uint32_t count = BucketCount(map);
		MapEntry** buckets = Buckets(map);
		if (!count || !buckets)
			return nullptr;
		int seen = 0;
		for (const MapEntry* entry = buckets[key % count]; entry && seen < mostEntries; entry = entry->next)
		{
			if (entry->key == key)
				return entry->value;
			++seen;
		}
		return nullptr;
	}
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See big_screen_parts.h.
#include "big_screen_parts.h"

#include "../engine/memory.h"
#include "../engine/references.h"
#include "../engine/scene.h"

int FindOnBigScreens(engine::NameList names, PropertyOfPart propertyOf, void* (&found)[kMostBigScreenParts])
{
	return engine::Guarded(-1, [&] {
		int count = 0;
		for (uint32_t id : engine::kBigScreens)
		{
			void* parts[kMostBigScreenParts];
			const int partCount = engine::PartsNamed(engine::LoadedHere(id), names, parts, kMostBigScreenParts);
			for (int i = 0; i < partCount && count < kMostBigScreenParts; ++i)
			{
				if (void* property = propertyOf(parts[i]))
					found[count++] = property;
			}
		}
		return count;
	});
}

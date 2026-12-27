// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See camera_pictures.h.
#include "camera_pictures.h"

#include "../engine/scene.h"
#include "../util/log.h"
#include "big_screen_parts.h"

#include <algorithm>

namespace
{
	constexpr engine::Placement kInItsPlace = {};
}

void CameraPictures::Frame(double now)
{
	if (lookTimer_.IsDue(now))
		Look();
	for (const auto& place : places_)
		place->Show(kInItsPlace);
}

void CameraPictures::Leave()
{
	while (places_.Count())
		Drop(places_.Count() - 1);
	lookTimer_.Reset();
}

// Takes the pictures that are new here, and gives back those that are gone.
void CameraPictures::Look()
{
	void* found[kMostBigScreenParts];
	const int count = FindOnBigScreens(engine::kParts_SmallScreens, engine::TexturingOf, found);
	if (count < 0)
		return;
	for (int i = 0; i < count; ++i)
	{
		if (Has(found[i]) || !places_.Free().Take(found[i]))
			continue;
		places_.UseFree();
		Log("cameras: a small screen's picture stays in its place (%zu)", places_.Count());
	}
	for (size_t i = places_.Count(); i-- > 0;)
		if (std::find(found, found + count, places_[i].Property()) == found + count)
			Drop(i);
}

bool CameraPictures::Has(const void* texturing) const
{
	return std::any_of(places_.begin(), places_.end(),
	                   [=](const auto& place) { return place->Property() == texturing; });
}

void CameraPictures::Drop(size_t index)
{
	places_[index].GiveBack();
	places_.SetFree(index);
}

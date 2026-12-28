// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See light_band.h.
#include "light_band.h"

#include "../engine/scene.h"
#include "big_screen_parts.h"

#include <algorithm>

namespace
{
	// The band moves by 0.06 in a second at most, always in the same direction. Whatever is more than this in one frame
	// is a jump.
	constexpr float kLongestStep = 0.03f;
}

LightBand g_lightBand;

void LightBand::Frame(double now)
{
	if (lookTimer_.IsDue(now))
		Look();
	for (const auto& band : bands_)
		MoveOn(*band);
}

void LightBand::MoveOn(Band& band)
{
	engine::Placement placement = band.place.Wanted();
	const float step = placement.v - band.wanted;
	if (step >= 0 && step <= kLongestStep)
		band.step = step;
	band.wanted = placement.v;
	band.shown += band.step;
	placement.v = band.shown;
	band.place.Show(placement);
}

void LightBand::Leave()
{
	while (bands_.Count())
		Drop(bands_.Count() - 1);
	lookTimer_.Reset();
}

// Takes the bands that are new here, and gives back those that are gone.
void LightBand::Look()
{
	void* found[kMostBigScreenParts];
	const int count = FindOnBigScreens(engine::kParts_BigScreenLine, engine::TexturingOf, found);
	if (count < 0)
		return;
	for (int i = 0; i < count; ++i)
	{
		if (Has(found[i]) || !bands_.Free().place.Take(found[i]))
			continue;
		Band& band = bands_.UseFree();
		band.wanted = band.place.Wanted().v;
		band.step = 0;
		band.shown = band.wanted;
	}
	for (size_t i = bands_.Count(); i-- > 0;)
		if (std::find(found, found + count, bands_[i].place.Property()) == found + count)
			Drop(i);
}

bool LightBand::Has(const void* texturing) const
{
	return std::any_of(bands_.begin(), bands_.end(),
	                   [=](const auto& band) { return band->place.Property() == texturing; });
}

void LightBand::Drop(size_t index)
{
	bands_[index].place.GiveBack();
	bands_.SetFree(index);
}

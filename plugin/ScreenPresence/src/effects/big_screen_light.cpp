// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See big_screen_light.h.
#include "big_screen_light.h"

#include "../engine/scene.h"
#include "../settings/config.h"
#include "big_screen_parts.h"

#include <algorithm>

namespace
{
	constexpr int kAsInTheGame = 100;  // percent

	// The light that the pictures have most of the time. Measured in the game's animations, where it goes from 0.88 to
	// 0.95. The drops are made deeper or flatter from here.
	constexpr float kUsualLight = 0.935f;

	// Outside of this the picture is being switched on or off, which isn't a flicker.
	constexpr float kDarkestFlicker = 0.7f;
	constexpr float kBrightestFlicker = 1.1f;

	// The light with drops that are so many times as deep.
	engine::Light WithFlicker(engine::Light light, float depth)
	{
		for (float& color : light)
			if (color > kDarkestFlicker && color < kBrightestFlicker)
				color = std::max(0.0f, kUsualLight + (color - kUsualLight) * depth);
		return light;
	}
}

BigScreenLight g_bigScreenLight;

void BigScreenLight::Frame(double now)
{
	if (g_config.bigScreenFlicker == kAsInTheGame)
	{
		Leave();
		return;
	}
	if (lookTimer_.IsDue(now))
		Look();
	for (const auto& light : lights_)
		light->Show(WithFlicker(light->Wanted(), g_config.bigScreenFlicker / 100.0f));
}

void BigScreenLight::Leave()
{
	while (lights_.Count())
		Drop(lights_.Count() - 1);
	lookTimer_.Reset();
}

// Takes the lights that are new here, and gives back those that are gone.
void BigScreenLight::Look()
{
	void* found[kMostBigScreenParts];
	const int count = FindOnBigScreens(engine::kParts_BigScreenPictures, engine::MaterialOf, found);
	if (count < 0)
		return;
	for (int i = 0; i < count; ++i)
		if (!Has(found[i]) && lights_.Free().Take(found[i]))
			lights_.UseFree();
	for (size_t i = lights_.Count(); i-- > 0;)
	{
		if (std::find(found, found + count, lights_[i].Real()) == found + count)
			Drop(i);
		else
			lights_[i].TakeNewControllers();
	}
}

bool BigScreenLight::Has(const void* material) const
{
	return std::any_of(lights_.begin(), lights_.end(),
	                   [=](const auto& light) { return light->Real() == material; });
}

// The game has this light back, as its animations want it now.
void BigScreenLight::Drop(size_t index)
{
	lights_[index].ShowWanted();
	lights_[index].GiveBack();
	lights_.SetFree(index);
}

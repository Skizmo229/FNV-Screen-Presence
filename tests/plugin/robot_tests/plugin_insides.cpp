// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See plugin_insides.h.
#include "plugin_insides.h"

#include "effects/sound_effects.h"
#include "faces/face_limits.h"
#include "glass/picture_view.h"
#include "robots/cracked_screens.h"
#include "robots/faceless_pictures.h"

#include <algorithm>
#include <vector>

namespace
{
	bool IsOneOf(const FacelessPictures& pictures, const IDirect3DTexture9* texture)
	{
		for (int i = 0; i < FacelessPictures::kPictures; ++i)
		{
			if (texture && texture == pictures.At(i))
				return true;
		}
		return false;
	}
}

bool insides::IsSnowOrDarkGlass(const IDirect3DTexture9* texture)
{
	const std::vector<FacelessPictures*>& all = AllFacelessPictures();
	return std::any_of(all.begin(), all.end(), [=](const auto* pictures) { return IsOneOf(*pictures, texture); });
}

bool insides::IsSnowOrDarkGlass(const IDirect3DTexture9* texture, const face::ScreenColour& colour)
{
	const std::vector<FacelessPictures*>& all = AllFacelessPictures();
	return std::any_of(all.begin(), all.end(), [&](const auto* pictures) {
		return pictures->Colour() == colour && pictures->AreReady() && IsOneOf(*pictures, texture);
	});
}

crt_glass::CrackLook insides::CracksOf(uint32_t robot)
{
	return g_crackedScreens.KnownLookOf(robot);
}

bool insides::ShouldSlip(uint32_t robot, double now)
{
	return g_randomGlitches.ShouldSlip(robot, now);
}

engine::Placement insides::RollInDrawing(uint32_t robot, double now)
{
	crt_glass::View view;
	g_pictureRolls.RollInDrawing(robot, now, view);
	engine::Placement roll;
	if (!view.roll.ChangesPicture())
		return roll;
	roll.u = view.roll.runAcross;
	roll.v = view.roll.runDown;
	roll.wide = view.roll.visibleWidth;
	roll.high = view.roll.visibleHeight;
	return roll;
}

RandomGlitches::Glitch insides::NextGlitch(uint32_t robot, double now)
{
	return ShouldSlip(robot, now) ? RandomGlitches::kSlip : g_randomGlitches.StartOnGlass(robot, now, true);
}

void insides::ReleaseLight(uint32_t robot)
{
	g_pictureRolls.ReleaseLight(robot);
}

void insides::AllowLight(uint32_t robot)
{
	g_pictureRolls.AllowLight(robot);
}

void insides::MarkSoundAsOurs(uint32_t sound)
{
	sound_effects::MarkAsOurs(sound);
}

bool insides::KeepsGlassOf(uint32_t robot)
{
	return g_deathScreen.Keeps(robot);
}

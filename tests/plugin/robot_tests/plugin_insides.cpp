// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See plugin_insides.h.
#include "plugin_insides.h"

#include "effects/sound_effects.h"
#include "faces/face_limits.h"
#include "glass/picture_view.h"
#include "robots/faceless_pictures.h"

bool insides::IsSnowOrDarkGlass(const IDirect3DTexture9* texture)
{
	for (int i = 0; i < FacelessPictures::kSnow; ++i)
	{
		if (texture == g_facelessPictures.Snow(i))
			return true;
	}
	for (int step = face::kFacelessStep; step < face::kOffSteps; ++step)
	{
		if (texture == g_facelessPictures.Off(step))
			return true;
	}
	return false;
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

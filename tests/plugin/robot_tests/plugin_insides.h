// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What the tests ask parts of the plugin that nobody can see from outside. Nearly everything is tested by what is on
// the screens; this is the rest. All of it is here, so that only this file changes with those parts.
#pragma once

// The parts of the plugin that some tests run by themselves, with the names of their objects:
#include "effects/big_screen_light.h"
#include "effects/camera_pictures.h"
#include "effects/death_screen.h"
#include "effects/glass_overlays.h"
#include "effects/light_band.h"
#include "effects/picture_rolls.h"
#include "effects/random_glitches.h"
#include "engine/picture_place.h"
#include "faces/face_look.h"
#include "glass/cracks.h"
#include "robots/crackle_watcher.h"

#include <d3d9.h>

#include <cstdint>

namespace insides
{
	// Whether a texture is one of the pictures that show no face: snow, or a screen that is off.
	bool IsSnowOrDarkGlass(const IDirect3DTexture9* texture);
	// And whether it is one of those for a screen of this colour.
	bool IsSnowOrDarkGlass(const IDirect3DTexture9* texture, const face::ScreenColour& colour);

	// Which cracks the glass of a robot's screen has.
	crt_glass::CrackLook CracksOf(uint32_t robot);

	// ---- the random glitches of a robot's picture, seen from whoever draws its face live

	// Whether the picture should slip now. Asking also says that this robot has a drawn face.
	bool ShouldSlip(uint32_t robot, double now);

	// How the picture is to roll behind the glass now. Asking also says that its texture has to stay where it is.
	engine::Placement RollInDrawing(uint32_t robot, double now);

	// Both at once, for a robot with everything: which glitch begins on it now. To be asked in every frame.
	RandomGlitches::Glitch NextGlitch(uint32_t robot, double now);

	// Somebody else needs the light of this robot's glass, or no longer.
	void ReleaseLight(uint32_t robot);
	void AllowLight(uint32_t robot);

	// The plugin has begun to play this sound itself.
	void MarkSoundAsOurs(uint32_t sound);

	// Whether the glass of a dead robot is kept in its place.
	bool KeepsGlassOf(uint32_t robot);
}

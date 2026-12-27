// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The place of a picture on its glass, taken out of the hands of the game's animations. They move, turn and stretch
// the pictures on the screens with five small controllers, one for each number of the place, which write into the
// "map" of the part's texturing property. Here they get a map of our own to write into, and what is seen of that is up
// to us.
//
// Like a stand-in (controller_stand_in.h), such an object may never be destroyed, only used again. Every function is
// guarded.
#pragma once

#include "fallout_nv_1_4_0_525.h"

#include <cstdint>

namespace engine
{
	// Where a picture lies on its part. The default is at rest: the whole picture, exactly on the part.
	struct Placement
	{
		float u = 0;     // moved to the side, in widths of the picture
		float v = 0;     // and up or down, in heights
		float turn = 0;  // in radians
		float wide = 1;  // how much of the picture's width the part shows
		float high = 1;
	};

	// The same as the game has it (NiTextureTransform; TextureTransform in JIP LN NVSE).
	struct TextureTransform
	{
		Placement placement;
		float middle[2];
		uint8_t changed;  // not 0: the game works out its matrix anew
		uint8_t unused[3];
		float matrix[9];
		uint32_t method;
	};
	static_assert(sizeof(TextureTransform) == 0x48, "has to be as in the game");

	class PicturePlace
	{
	public:
		// Takes the picture of a part by its texturing property (TexturingOf in scene.h), which is held from now on.
		// False if the game has never moved this picture yet; then it can be tried again later.
		bool Take(void* texturing);

		// Everything as the game made it, and the picture where its animations want it.
		void GiveBack();

		// The property that is taken; null if there is none.
		void* Property() const { return property_; }

		// Where the animations want the picture.
		const Placement& Wanted() const { return wanted_.placement; }

		// Shows it there.
		void Show(const Placement& placement);

	private:
		void* MapOf(const void* controller) const;
		void* FindMap() const;

		TextureTransform wanted_ = {};              // here the controllers write into,
		uint8_t ownMap_[kSizeOf_TextureMap] = {};   // because this map says so
		void* realMap_ = nullptr;                   // the property's own
		void* property_ = nullptr;
	};
}

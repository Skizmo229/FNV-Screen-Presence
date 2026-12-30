// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// A picture of its own for one robot. All robots of a kind have the same texture on their screens, so to show another
// picture on only one of them its screen gets a copy of the game's texture object, as the game's own script command
// SetSecuritronExpression puts another texture there. What the copy shows is up to us.
//
// The game may hold on to a copy for longer than anybody here knows. So a copy is never freed; it is only used again
// once nothing but the plugin refers to it: robots/texture_copies.h keeps them. For the game's thread.
#pragma once

#include "fallout_nv_1_4_0_525.h"

#include <d3d9.h>

#include <cstdint>

namespace engine
{
	class TextureCopy
	{
	public:
		// Puts it on a screen (PictureShaderOf in scene.h), instead of the texture that is there. From now on it is in
		// use.
		void PutOn(void* shader);

		// Puts the game's texture back on the screen of that robot, if it is still loaded and still shows this copy;
		// otherwise like ShowOriginal. No longer in use after that. Guarded.
		void TakeOff(uint32_t id, void* ref);

		// Shows the game's own picture from now on, wherever the game still has it. No longer in use after that.
		void ShowOriginal();

		// A robot that had it shows it again.
		void UseAgain() { inUse_ = true; }

		// What it shows: a texture that the caller keeps alive.
		void SetPicture(IDirect3DBaseTexture9* picture);

		// What the texture instead of which it is there shows now. Only while it is in use.
		void ShowWhatIsBehind();

		// To be called now and then: once the game has let go of a copy that isn't in use, lets go of the game's
		// texture.
		void Clean();

		// Whether it can be put on a screen: it isn't in use, and nothing in the game has it any more.
		bool IsFree() const { return !inUse_ && !original_; }

		// Whether this texture object of the game's is this copy.
		bool Is(const void* texture) const { return texture == texture_; }

		// The game's texture instead of which it is shown; null if there is none.
		void* Original() const { return original_; }

	private:
		void CopyFrom(void* original);
		bool Undo(uint32_t id, void* ref);
		uint32_t& References();

		alignas(16) uint8_t texture_[kSizeOf_SourceTexture];
		alignas(16) uint8_t data_[kSizeOf_TextureData];
		void* original_ = nullptr;  // the screen's reference to it is ours now
		bool inUse_ = false;        // by one of our robots
	};
}

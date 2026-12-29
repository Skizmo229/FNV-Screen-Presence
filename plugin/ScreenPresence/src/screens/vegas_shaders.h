// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What the mod Vegas Shaders needs of those who fill textures again and again. Some of its test versions (Beyond Edition
// since alpha 6, seen in the game with alpha 14) draw the screens with a renderer of their own, and that goes past
// Direct3D 9 in two ways:
//
// - Direct3D brings a texture that was filled anew to the graphics card when something is drawn with it. Theirs draws
//   without telling Direct3D, so every picture would stand still. PictureIsWritten brings it there at once.
// - It knows a texture by its address, until the player enters another cell. If one of ours were freed and a new one came
//   to lie at the same address, the old picture would be seen again. So textures are kept, and used again, until then.
//
// Without Vegas Shaders nothing of this happens. For the game's thread.
#pragma once

#include <d3d9.h>

namespace vegas_shaders
{
	// Whether it is here. To be called once all plugins are loaded.
	void LookForIt();

	// The same without looking, for the tests.
	void SetHere(bool isHere);

	// The size of a texture, as Direct3D has it.
	struct TextureSize
	{
		UINT width;
		UINT height;
		UINT levels;
	};

	// Whoever has written into a texture says so, once for all that was written in one go.
	void PictureIsWritten(IDirect3DTexture9* texture);

	// Instead of releasing a texture that isn't needed any more: it is released, or kept.
	void LetGo(IDirect3DTexture9* texture);

	// A kept texture of that size, which belongs to the caller now; null if there is none.
	IDirect3DTexture9* TakeKept(const TextureSize& size);

	// Once per frame: releases what was kept long enough.
	void Frame(double now);

	// The game exits: releases all that is kept.
	void Leave();
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The game's textures: which are loaded, from which files, and the picture (a Direct3D texture) that each one shows.
// The picture can be replaced: the game draws whatever it finds there.
//
// Only a texture that is on the graphics card has "texture data", and in that the picture. Not guarded.
#pragma once

#include <d3d9.h>

#include <string>
#include <vector>

namespace engine
{
	// The game's Direct3D device; null until it has made one.
	IDirect3DDevice9* Device();

	// Whether a path ends with this file name (or the end of a path). Upper and lower case are the same.
	bool EndsLike(const char* path, const char* end);

	// The data of every loaded texture that comes from this file (its name, or the end of its path). Several can.
	// None if the name is empty.
	std::vector<void*> LoadedTextureData(const std::string& file);

	// The picture in a texture's data. The data holds a reference to it: who replaces it has to care for both.
	IDirect3DBaseTexture9*& PictureIn(void* textureData);

	// The texture on the screen with this shader (PictureShaderOf in scene.h); null for null.
	void* TextureOn(const void* shader);

	// The path of the file from which a texture comes; null for null, and if it comes from none.
	const char* PathOf(const void* texture);

	// The same, but null as well while the texture isn't on the graphics card yet.
	const char* PathIfLoaded(const void* texture);
}

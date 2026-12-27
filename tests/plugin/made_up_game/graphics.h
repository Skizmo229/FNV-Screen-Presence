// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The game's Direct3D device, a real one, and the textures that it has loaded. A texture of the game is an object that
// knows its file, and has another object with the picture in it: a Direct3D texture. That one is what the plugin
// replaces, and what is seen on the screens.
#pragma once

#include "game_object.h"

#include <d3d9.h>

#include <initializer_list>

namespace made_up_game
{
	class Graphics
	{
	public:
		// Throws a std::runtime_error if there is no device to be had.
		Graphics();

		IDirect3DDevice9* Device() const { return device_; }

	private:
		IDirect3DDevice9* device_ = nullptr;
		GameObject renderer_;
	};

	struct TextureSize
	{
		UINT width = 256;
		UINT height = 256;
		UINT levels = 1;
	};

	class GameTexture : public NiObject
	{
	public:
		// path: from which file it comes. The picture itself is black.
		GameTexture(const Graphics& graphics, const char* path, const TextureSize& size = {});

		// What the game shows for it now.
		IDirect3DTexture9* Shown() const { return data_.At<IDirect3DTexture9*>(engine::kTextureData_Picture); }

		// The picture from the file, which the game had loaded.
		IDirect3DTexture9* Original() const { return original_; }
		bool ShowsOriginal() const { return Shown() == original_; }

		// How many hold that one: 1 if only the game does.
		ULONG HoldersOfOriginal() const;

		// The game has loaded the file again: the original is there, and what was in its place isn't held any more.
		void LoadAgain();

		// The file is another one now: a texture like this, but with another face.
		void SetPath(const char* path) { At<const char*>(engine::kSourceTexture_Path) = path; }

	private:
		GameObject data_;
		IDirect3DTexture9* original_ = nullptr;
	};

	// The game's list of all its textures has these.
	void ListTextures(std::initializer_list<GameTexture*> textures);
}

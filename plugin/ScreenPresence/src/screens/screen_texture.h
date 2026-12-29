// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// A picture of the game that the plugin replaces. The game keeps a list of all its textures, each with the name of the
// file it was made from and with a Direct3D texture. A ScreenTexture finds those that show its file, puts a Direct3D
// texture of our own in their place, and gives the original back at the end. Some only use the texture of our own, and
// put it onto a screen in another way (robots/face_changes.h). For the game's own thread.
#pragma once

#include <windows.h>
#include <d3d9.h>

#include <cstdint>
#include <string>
#include <vector>

class ScreenTexture
{
public:
	// name: for the log.
	explicit ScreenTexture(const char* name = "") : name_(name) {}
	ScreenTexture(const ScreenTexture&) = delete;
	ScreenTexture& operator=(const ScreenTexture&) = delete;
	// No destructor: when the game exits, the Direct3D device may be gone before this is. Free() gives everything back.

	void SetName(const char* name) { name_ = name; }

	// Which picture it replaces: the name of its file, or the end of its path. Upper and lower case are the same.
	void SetFile(const std::string& file) { file_ = file; }
	const std::string& File() const { return file_; }

	// Whether the game has that picture in memory now.
	bool IsLoaded() const { return !FindTextureData().empty(); }

	// The Direct3D texture with which the game shows that picture now; null if there is none.
	IDirect3DBaseTexture9* GameTexture() const;

	// Makes our own texture with that many points and levels (the full picture, and copies of half the size each); one
	// that has them already stays. False if there can't be one.
	bool EnsureSize(UINT width, UINT height, UINT levels = 1);

	// Our own texture; null as long as there is none.
	IDirect3DTexture9* Texture() const { return texture_; }

	// Fills our own texture, and says so. pixels: BGRX, the full picture and then each smaller copy.
	void Upload(const std::vector<uint8_t>& pixels);

	// To be called by those who have filled Texture() themselves, once for all they have written in one go.
	void IsFilled();

	// Puts our own texture in the place of the game's, wherever the picture is loaded. Has to be called again and
	// again, because the game may load the picture anew at any time. Returns in how many places ours is now.
	size_t Apply();

	// Puts the game's own textures back.
	void Restore();

	// The same, and gives back our own texture.
	void Free();

	// For the statistics in the log: how often our texture was filled, and how long that took on average.
	int Uploads() const { return uploads_; }
	double AverageUploadMs() const { return uploads_ ? uploadMs_ / uploads_ : 0; }
	void ResetCounters();

	// Whether our texture has been filled since ResetCounters().
	bool HasPicture() const { return uploads_ > 0; }

private:
	// A place where our texture has taken over.
	struct Replaced
	{
		void* textureData;  // of the game (NiDX9SourceTextureData)
		IDirect3DBaseTexture9* original;
	};

	std::vector<void*> FindTextureData() const;
	bool Create(UINT width, UINT height, UINT levels);

	std::string file_;
	const char* name_;
	std::vector<Replaced> replaced_;
	IDirect3DTexture9* texture_ = nullptr;
	UINT width_ = 0;
	UINT height_ = 0;
	UINT levels_ = 0;
	int uploads_ = 0;
	double uploadMs_ = 0;
};

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See textures.h.
#include "textures.h"

#include "memory.h"

#include <cstring>

namespace
{
	using namespace engine;

	constexpr int kMostTextures = 1000000;  // in case the game's list has no end

	// The data of a texture from a file, if it is on the graphics card.
	void* DataOf(const void* texture)
	{
		return OnlyIf(At<void*>(texture, kTexture_Data), kVtbl_NiDX9SourceTextureData);
	}
}

IDirect3DDevice9* engine::Device()
{
	const void* renderer = Global<void*>(kAddr_Renderer);
	return renderer ? At<IDirect3DDevice9*>(renderer, kRenderer_Device) : nullptr;
}

bool engine::EndsLike(const char* path, const char* end)
{
	const size_t length = strlen(path);
	const size_t endLength = strlen(end);
	return length >= endLength && !_stricmp(path + length - endLength, end);
}

std::vector<void*> engine::LoadedTextureData(const std::string& file)
{
	std::vector<void*> found;
	if (file.empty())  // every path ends with nothing
		return found;
	CRITICAL_SECTION* lock = &Global<CRITICAL_SECTION>(kAddr_TextureListLock);
	EnterCriticalSection(lock);
	int seen = 0;
	for (const void* texture = Global<void*>(kAddr_TextureList); texture && seen < kMostTextures; ++seen)
	{
		const char* path = PathOf(texture);
		void* data = path && EndsLike(path, file.c_str()) ? DataOf(texture) : nullptr;
		if (data)
			found.push_back(data);
		texture = At<void*>(texture, kTexture_Next);
	}
	LeaveCriticalSection(lock);
	return found;
}

IDirect3DBaseTexture9*& engine::PictureIn(void* textureData)
{
	return At<IDirect3DBaseTexture9*>(textureData, kTextureData_Picture);
}

void* engine::TextureOn(const void* shader)
{
	return shader ? At<void*>(shader, kShader_Texture) : nullptr;
}

const char* engine::PathOf(const void* texture)
{
	return IsA(texture, kVtbl_NiSourceTexture) ? At<const char*>(texture, kSourceTexture_Path) : nullptr;
}

const char* engine::PathIfLoaded(const void* texture)
{
	const char* path = PathOf(texture);
	return path && DataOf(texture) ? path : nullptr;
}

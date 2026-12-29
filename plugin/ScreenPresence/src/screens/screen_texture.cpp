// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See screen_texture.h. Who holds which texture: the game's texture data owns a reference to its Direct3D texture, and
// releases it when the picture is unloaded. While ours is in its place it owns a reference to ours, and the one to the
// original is kept in replaced_.
#include "screen_texture.h"

#include "../engine/textures.h"
#include "../util/clock.h"
#include "../util/log.h"
#include "vegas_shaders.h"

#include <algorithm>
#include <cstring>

namespace
{
	bool Contains(const std::vector<void*>& list, void* textureData)
	{
		return std::find(list.begin(), list.end(), textureData) != list.end();
	}
}

IDirect3DBaseTexture9* ScreenTexture::GameTexture() const
{
	const std::vector<void*> loaded = FindTextureData();
	return loaded.empty() ? nullptr : engine::PictureIn(loaded[0]);
}

bool ScreenTexture::EnsureSize(UINT width, UINT height, UINT levels)
{
	if (texture_ && width_ == width && height_ == height && levels_ == levels)
		return true;
	Free();
	texture_ = vegas_shaders::TakeKept({width, height, levels});
	if (texture_)
		Log("texture: %s: has a kept one, %ux%u, %u level(s)", name_, width, height, levels);
	else if (!Create(width, height, levels))
		return false;
	width_ = width;
	height_ = height;
	levels_ = levels;
	return true;
}

bool ScreenTexture::Create(UINT width, UINT height, UINT levels)
{
	IDirect3DDevice9* device = engine::Device();
	if (!device)
	{
		Log("texture: no D3D device yet");
		return false;
	}
	// a managed texture survives when the device is reset, as by Alt+Tab in full screen
	const HRESULT result =
		device->CreateTexture(width, height, levels, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &texture_, nullptr);
	if (FAILED(result))
	{
		Log("texture: %s: CreateTexture %ux%u failed (hr=0x%08X)", name_, width, height, static_cast<unsigned>(result));
		texture_ = nullptr;
		return false;
	}
	Log("texture: %s: created %ux%u, %u level(s)", name_, width, height, levels);
	return true;
}

void ScreenTexture::Upload(const std::vector<uint8_t>& pixels)
{
	const LONGLONG start = Now();
	const uint8_t* from = pixels.data();
	for (UINT level = 0; level < levels_; ++level)
	{
		const UINT height = (std::max)(1u, height_ >> level);
		const size_t rowBytes = static_cast<size_t>((std::max)(1u, width_ >> level)) * 4;
		D3DLOCKED_RECT locked;
		if (SUCCEEDED(texture_->LockRect(level, &locked, nullptr, 0)))
		{
			uint8_t* to = static_cast<uint8_t*>(locked.pBits);
			for (UINT y = 0; y < height; ++y)
				memcpy(to + static_cast<size_t>(y) * locked.Pitch, from + y * rowBytes, rowBytes);
			texture_->UnlockRect(level);
		}
		from += rowBytes * height;
	}
	IsFilled();
	uploadMs_ += (Now() - start) / 1e4;
}

void ScreenTexture::IsFilled()
{
	vegas_shaders::PictureIsWritten(texture_);
	++uploads_;
}

size_t ScreenTexture::Apply()
{
	const std::vector<void*> loaded = FindTextureData();
	// what the game has unloaded: it has released our texture itself
	const auto isUnloaded = [&](const Replaced& place) { return !Contains(loaded, place.textureData); };
	replaced_.erase(std::remove_if(replaced_.begin(), replaced_.end(), isUnloaded), replaced_.end());
	for (void* textureData : loaded)
	{
		IDirect3DBaseTexture9*& shown = engine::PictureIn(textureData);
		if (shown == texture_)
			continue;
		// the game may have put another texture where ours was
		const auto isThisOne = [&](const Replaced& place) { return place.textureData == textureData; };
		replaced_.erase(std::remove_if(replaced_.begin(), replaced_.end(), isThisOne), replaced_.end());
		replaced_.push_back({textureData, shown});
		texture_->AddRef();
		shown = texture_;
		Log("swap: %s: texture data %p now shows ours (original %p kept)", name_, textureData,
		    replaced_.back().original);
	}
	return replaced_.size();
}

void ScreenTexture::Restore()
{
	if (replaced_.empty())
		return;
	const std::vector<void*> loaded = FindTextureData();
	for (const Replaced& place : replaced_)
	{
		if (!Contains(loaded, place.textureData))
			continue;
		IDirect3DBaseTexture9*& shown = engine::PictureIn(place.textureData);
		if (shown != texture_)
			continue;
		shown = place.original;
		texture_->Release();
	}
	Log("restore: %s: original back on %zu texture(s)", name_, replaced_.size());
	replaced_.clear();
}

void ScreenTexture::Free()
{
	Restore();
	if (texture_)
		vegas_shaders::LetGo(texture_);
	texture_ = nullptr;
}

void ScreenTexture::ResetCounters()
{
	uploads_ = 0;
	uploadMs_ = 0;
}

std::vector<void*> ScreenTexture::FindTextureData() const
{
	return engine::LoadedTextureData(file_);
}

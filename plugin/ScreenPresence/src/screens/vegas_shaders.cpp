// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See vegas_shaders.h.
#include "vegas_shaders.h"

#include "../engine/references.h"
#include "../util/log.h"

#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace
{
	// So long after the player has entered another cell, frames have been drawn there, and the renderer has forgotten the
	// textures from before.
	constexpr double kForgottenSeconds = 5;

	constexpr double kStillThere = -1;

	struct Kept
	{
		IDirect3DTexture9* texture;
		const void* cell;  // in which it was let go of
		double leftAt;     // when the player was first seen in another one
	};

	bool s_isHere = false;
	const void* s_cell = nullptr;  // where the player is, or was last: while a game is loaded, that is nowhere
	std::vector<Kept>& s_kept = *new std::vector<Kept>;  // never destroyed: the device may be gone before

	// Whether the player has been in another cell for long enough.
	bool IsForgotten(Kept& kept, double now)
	{
		if (s_cell == kept.cell)
			kept.leftAt = kStillThere;
		else if (kept.leftAt == kStillThere)
			kept.leftAt = now;
		return kept.leftAt != kStillThere && now - kept.leftAt >= kForgottenSeconds;
	}

	// Whether nothing else, such as the game, has this texture any more.
	bool IsOnlyOurs(IDirect3DTexture9* texture)
	{
		texture->AddRef();
		return texture->Release() == 1;
	}

	bool HasSize(IDirect3DTexture9* texture, const vegas_shaders::TextureSize& size)
	{
		D3DSURFACE_DESC largest;
		return texture->GetLevelCount() == size.levels && SUCCEEDED(texture->GetLevelDesc(0, &largest)) &&
		       largest.Width == size.width && largest.Height == size.height;
	}
}

void vegas_shaders::LookForIt()
{
	SetHere(GetModuleHandleW(L"VegasShaders.dll") != nullptr);
	if (s_isHere)
		Log("Vegas Shaders is here: pictures are sent to the graphics card at once");
}

void vegas_shaders::SetHere(bool isHere)
{
	s_isHere = isHere;
}

void vegas_shaders::PictureIsWritten(IDirect3DTexture9* texture)
{
	if (s_isHere)
		texture->PreLoad();
}

void vegas_shaders::LetGo(IDirect3DTexture9* texture)
{
	if (s_isHere)
		s_kept.push_back({texture, s_cell, kStillThere});
	else
		texture->Release();
}

IDirect3DTexture9* vegas_shaders::TakeKept(const TextureSize& size)
{
	const auto fits = [&](const Kept& kept) { return HasSize(kept.texture, size) && IsOnlyOurs(kept.texture); };
	const auto found = std::find_if(s_kept.begin(), s_kept.end(), fits);
	if (found == s_kept.end())
		return nullptr;
	IDirect3DTexture9* const texture = found->texture;
	s_kept.erase(found);
	return texture;
}

void vegas_shaders::Frame(double now)
{
	if (!s_isHere)
		return;
	if (const void* cell = engine::PlayersCell())
		s_cell = cell;
	for (size_t i = s_kept.size(); i-- > 0;)
	{
		if (!IsForgotten(s_kept[i], now))
			continue;
		s_kept[i].texture->Release();
		s_kept.erase(s_kept.begin() + i);
	}
}

void vegas_shaders::Leave()
{
	for (const Kept& kept : s_kept)
		kept.texture->Release();
	s_kept.clear();
}

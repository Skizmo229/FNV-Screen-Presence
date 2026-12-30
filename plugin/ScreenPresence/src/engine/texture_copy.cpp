// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See texture_copy.h.
#include "texture_copy.h"

#include "memory.h"
#include "references.h"
#include "scene.h"
#include "textures.h"

#include <cstring>

namespace
{
	using namespace engine;

	constexpr uint32_t kOurReferences = 0x40000000;  // so many that the game never frees a copy

	// Puts another texture on a screen, and has the shader look at it.
	void SetTexture(void* shader, void* texture)
	{
		At<void*>(shader, kShader_Texture) = texture;
		At<uint32_t>(shader, kShader_LastRenderPass) = 0;
	}
}

uint32_t& engine::TextureCopy::References()
{
	return At<uint32_t>(texture_, kNiObject_References);
}

void engine::TextureCopy::CopyFrom(void* original)
{
	memcpy(texture_, original, sizeof(texture_));
	memcpy(data_, At<void*>(original, kTexture_Data), sizeof(data_));
	References() = kOurReferences;
	At<uint32_t>(data_, kNiObject_References) = kOurReferences;
	At<void*>(texture_, kTexture_Data) = data_;
	At<void*>(data_, kTextureData_Owner) = texture_;
	// it is in no list of the game
	At<void*>(texture_, kTexture_Previous) = nullptr;
	At<void*>(texture_, kTexture_Next) = nullptr;
}

void engine::TextureCopy::PutOn(void* shader)
{
	void* original = TextureOn(shader);
	CopyFrom(original);
	original_ = original;
	++References();
	SetTexture(shader, texture_);
	inUse_ = true;
}

bool engine::TextureCopy::Undo(uint32_t id, void* ref)
{
	return Guarded(false, [=] {
		// null once the robot has been deleted: its memory may be something else by now
		void* here = FormById(id);
		void* shader = here && here == ref ? PictureShaderOf(GlassOf(here)) : nullptr;
		if (!shader || !Is(TextureOn(shader)))
			return false;
		SetTexture(shader, original_);
		--References();
		original_ = nullptr;
		return true;
	});
}

void engine::TextureCopy::TakeOff(uint32_t id, void* ref)
{
	Undo(id, ref);
	ShowOriginal();
}

void engine::TextureCopy::ShowOriginal()
{
	inUse_ = false;
	if (original_)
		ShowWhatIsBehind();
}

void engine::TextureCopy::SetPicture(IDirect3DBaseTexture9* picture)
{
	PictureIn(data_) = picture;
}

void engine::TextureCopy::ShowWhatIsBehind()
{
	SetPicture(PictureIn(At<void*>(original_, kTexture_Data)));
}

void engine::TextureCopy::Clean()
{
	if (inUse_ || !original_ || References() != kOurReferences)
		return;
	void* original = original_;
	original_ = nullptr;
	LetGo(original);
}

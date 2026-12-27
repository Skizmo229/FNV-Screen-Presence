// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See picture_place.h.
#include "picture_place.h"

#include "memory.h"

#include <cstring>

namespace
{
	using namespace engine;

	constexpr int kMostControllers = 100;  // in case the list has no end

	TextureTransform*& TransformOf(void* map)
	{
		return At<TextureTransform*>(map, kTextureMap_Transform);
	}

	void*& MapIn(const void* controller)
	{
		return At<void*>(controller, kTextureController_Map);
	}

	// Calls visit(void* controller) for the controllers of a property that move a picture, until it returns true.
	template <typename Visitor>
	void VisitControllers(const void* property, Visitor visit)
	{
		void* controller = At<void*>(property, kNiObjectNET_Controllers);
		for (int seen = 0; controller && seen < kMostControllers; ++seen)
		{
			if (IsA(controller, kVtbl_NiTextureTransformController) && visit(controller))
				return;
			controller = At<void*>(controller, kController_Next);
		}
	}
}

// The map into which a controller writes, or will write as soon as it is needed; null for one of the shaders' maps.
void* engine::PicturePlace::MapOf(const void* controller) const
{
	if (At<bool>(controller, kTextureController_IsShaderMap))
		return nullptr;
	if (void* map = MapIn(controller))
		return map;
	void** maps = At<void**>(property_, kTexturing_Maps);
	const uint32_t index = At<uint32_t>(controller, kTextureController_MapIndex);
	return maps && index < At<uint16_t>(property_, kTexturing_MapsEnd) ? maps[index] : nullptr;
}

// The first map that the controllers of the property move.
void* engine::PicturePlace::FindMap() const
{
	void* map = nullptr;
	VisitControllers(property_, [&](const void* controller) {
		map = MapOf(controller);
		return map != nullptr;
	});
	return map;
}

bool engine::PicturePlace::Take(void* texturing)
{
	property_ = texturing;
	const bool taken = Guarded(false, [this] {
		void* map = FindMap();
		const TextureTransform* transform = map ? TransformOf(map) : nullptr;
		if (!transform)
			return false;
		wanted_ = *transform;
		memcpy(ownMap_, map, sizeof(ownMap_));
		TransformOf(ownMap_) = &wanted_;
		realMap_ = map;
		Hold(property_);
		VisitControllers(property_, [this](const void* controller) {
			if (MapOf(controller) == realMap_)
				MapIn(controller) = ownMap_;
			return false;
		});
		return true;
	});
	if (!taken)
		property_ = nullptr;
	return taken;
}

void engine::PicturePlace::Show(const Placement& placement)
{
	Guarded([&] {
		TextureTransform* transform = realMap_ ? TransformOf(realMap_) : nullptr;
		if (!transform || !memcmp(&transform->placement, &placement, sizeof(placement)))
			return;
		transform->placement = placement;
		transform->changed = 1;
	});
}

void engine::PicturePlace::GiveBack()
{
	if (!property_)
		return;
	Guarded([this] {
		VisitControllers(property_, [this](const void* controller) {
			if (MapIn(controller) == ownMap_)
				MapIn(controller) = realMap_;
			return false;
		});
		Show(Wanted());
		LetGo(property_);
	});
	property_ = nullptr;
	realMap_ = nullptr;
}

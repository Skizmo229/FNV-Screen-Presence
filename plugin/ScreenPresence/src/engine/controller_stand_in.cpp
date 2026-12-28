// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See controller_stand_in.h.
#include "controller_stand_in.h"

#include "memory.h"

#include <cstring>

namespace
{
	using namespace engine;

	constexpr uint32_t kManyReferences = 1 << 20;  // so many that the game never frees the copy
	constexpr int kMostControllers = 100;          // of one object, in case their list has no end
	constexpr int kMostParents = 30;               // from a bone up to the root of the skeleton

	void* FirstController(const void* object)
	{
		return At<void*>(object, kNiObjectNET_Controllers);
	}

	void* NextController(const void* controller)
	{
		return At<void*>(controller, kController_Next);
	}

	// Gives the controllers of that class on an object another target. Returns how many had the first one.
	int RedirectOwn(const void* object, uint32_t controllerClass, const void* from, void* to)
	{
		int changed = 0;
		int seen = 0;
		for (void* controller = FirstController(object); controller && seen < kMostControllers; ++seen)
		{
			void*& target = At<void*>(controller, kController_Target);
			if (IsA(controller, controllerClass) && target == from)
			{
				target = to;
				++changed;
			}
			controller = NextController(controller);
		}
		return changed;
	}

	// The same for a controller that moves many bones at once.
	int RedirectInList(const void* controller, const void* from, void* to)
	{
		void** targets = At<void**>(controller, kMultiTarget_Targets);
		if (!targets)
			return 0;
		int changed = 0;
		for (int i = 0; i < At<uint16_t>(controller, kMultiTarget_Count); ++i)
		{
			if (targets[i] == from)
			{
				targets[i] = to;
				++changed;
			}
		}
		return changed;
	}

	// A bone may be one of many that a controller further up moves; in the game it is one of 99, and that one hangs on
	// the root.
	int RedirectAbove(const void* bone, const void* from, void* to)
	{
		int changed = 0;
		const void* parent = At<void*>(bone, kNiAVObject_Parent);
		for (int level = 0; parent && level < kMostParents; ++level)
		{
			int seen = 0;
			for (void* controller = FirstController(parent); controller && seen < kMostControllers; ++seen)
			{
				if (IsA(controller, kVtbl_NiMultiTargetTransformController))
					changed += RedirectInList(controller, from, to);
				controller = NextController(controller);
			}
			parent = At<void*>(parent, kNiAVObject_Parent);
		}
		return changed;
	}
}

bool engine::ControllerStandIn::Take(void* object, size_t size, uint32_t controllerClass)
{
	if (!object || size > sizeof(copy_))
		return false;
	controllerClass_ = controllerClass;
	real_ = object;
	const bool taken = Guarded(false, [=] {
		memcpy(copy_, object, size);
		At<uint32_t>(copy_, kNiObject_References) = kManyReferences;
		At<void*>(copy_, kNiObjectNET_Controllers) = nullptr;  // the game looks for none there
		if (!Redirect(object, copy_))
			return false;
		Hold(object);
		return true;
	});
	if (!taken)
		real_ = nullptr;
	return taken;
}

void engine::ControllerStandIn::TakeNewControllers()
{
	if (real_)
		Guarded([this] { Redirect(real_, copy_); });
}

void engine::ControllerStandIn::GiveBack()
{
	if (!real_)
		return;
	Guarded([this] {
		Redirect(copy_, real_);
		LetGo(real_);
	});
	real_ = nullptr;
}

// Gives the controllers of the real object another target. Returns how many had the first one.
int engine::ControllerStandIn::Redirect(void* from, void* to)
{
	int changed = RedirectOwn(real_, controllerClass_, from, to);
	if (controllerClass_ == kVtbl_NiTransformController)
		changed += RedirectAbove(real_, from, to);
	return changed;
}

engine::Light engine::LightIn(const void* material)
{
	return At<Light>(material, kMaterial_Light);
}

bool engine::LightStandIn::Take(void* material)
{
	return material_.Take(material, kSizeOf_Material, kVtbl_NiMaterialColorController);
}

void engine::LightStandIn::Show(const Light& light)
{
	void* material = material_.Real();
	if (!material)
		return;
	Guarded([&] {
		Light& shown = At<Light>(material, kMaterial_Light);
		if (!memcmp(&shown, &light, sizeof(light)))
			return;
		shown = light;
		++At<uint32_t>(material, kMaterial_Revision);  // the game looks at it anew
	});
}

bool engine::FadeStandIn::Take(void* material)
{
	return material_.Take(material, kSizeOf_Material, kVtbl_NiAlphaController);
}

float engine::FadeStandIn::Wanted() const
{
	return At<float>(material_.Wanted(), kMaterial_Alpha);
}

void engine::FadeStandIn::Show(float alpha)
{
	void* material = material_.Real();
	if (!material)
		return;
	Guarded([=] {
		float& shown = At<float>(material, kMaterial_Alpha);
		if (shown == alpha)
			return;
		shown = alpha;
		++At<uint32_t>(material, kMaterial_Revision);
	});
}

engine::BonePlace engine::PlaceOf(const void* bone)
{
	static_assert(kNiAVObject_LocalScale == kNiAVObject_LocalPosition + 3 * sizeof(float));
	return At<BonePlace>(bone, kNiAVObject_LocalPosition);
}

bool engine::BoneStandIn::Take(void* bone)
{
	return bone_.Take(bone, kSizeOf_NiNode, kVtbl_NiTransformController);
}

void engine::BoneStandIn::Show(const BonePlace& place)
{
	void* bone = bone_.Real();
	if (!bone)
		return;
	Guarded([&] {
		BonePlace& shown = At<BonePlace>(bone, kNiAVObject_LocalPosition);
		if (memcmp(&shown, &place, sizeof(place)))
			shown = place;
	});
}

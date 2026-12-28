// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See animations.h.
#include "animations.h"

namespace
{
	using engine::Placement;

	constexpr uint32_t kSomeMethod = 2;  // how the game works out the matrix of a place; the plugin has to keep it

	static_assert(sizeof(Placement) == 5 * sizeof(float), "five numbers, one for each controller");

	float& NumberOf(Placement& placement, int which)
	{
		return (&placement.u)[which];
	}
	float NumberOf(const Placement& placement, int which)
	{
		return (&placement.u)[which];
	}
}

namespace made_up_game
{
	LightAnimation::LightAnimation(Material& material) : material_(material)
	{
		controller_.At<void*>(engine::kController_Target) = &material;
		material.At<void*>(engine::kNiObjectNET_Controllers) = &controller_;
	}

	void LightAnimation::Write(float light)
	{
		void* target = Target();
		for (int colour = 0; colour < 3; ++colour)
			engine::At<float>(target, engine::kMaterial_Light + colour * sizeof(float)) = light;
		++engine::At<uint32_t>(target, engine::kMaterial_Revision);
	}

	FadeAnimation::FadeAnimation(Material& material) : material_(material)
	{
		controller_.At<void*>(engine::kController_Target) = &material;
		material.At<void*>(engine::kNiObjectNET_Controllers) = &controller_;
	}

	void FadeAnimation::Write(float alpha)
	{
		engine::At<float>(Target(), engine::kMaterial_Alpha) = alpha;
		++engine::At<uint32_t>(Target(), engine::kMaterial_Revision);
	}

	MovingPicture::MovingPicture()
	{
		seen_.middle[0] = 0.5f;
		seen_.middle[1] = 0.5f;
		seen_.method = kSomeMethod;
		map_.At<engine::TextureTransform*>(engine::kTextureMap_Transform) = &seen_;
		texturing_.At<void**>(engine::kTexturing_Maps) = maps_;
		texturing_.At<uint16_t>(engine::kTexturing_MapsEnd) = 1;
		texturing_.At<void*>(engine::kNiObjectNET_Controllers) = &controllers_[0];
		for (int i = 0; i < kNumbers; ++i)
		{
			GameObject& controller = controllers_[i];
			controller.Class() = engine::kVtbl_NiTextureTransformController;
			controller.At<void*>(engine::kController_Next) = i + 1 < kNumbers ? &controllers_[i + 1] : nullptr;
			controller.At<void*>(engine::kTextureController_Map) = i > 0 ? &map_ : nullptr;
		}
	}

	void MovingPicture::Write(const Placement& placement)
	{
		for (int i = 0; i < kNumbers; ++i)
		{
			void*& map = controllers_[i].At<void*>(engine::kTextureController_Map);
			if (!map)
				map = &map_;
			auto* place = engine::At<engine::TextureTransform*>(map, engine::kTextureMap_Transform);
			float& number = NumberOf(place->placement, i);
			if (number == NumberOf(placement, i))
				continue;
			number = NumberOf(placement, i);
			place->changed = 1;
		}
		seen_.changed = 0;  // the game has drawn it
	}

	bool MovingPicture::IsUntouched() const
	{
		for (const GameObject& controller : controllers_)
		{
			const void* map = controller.At<void*>(engine::kTextureController_Map);
			const bool isUnused = &controller == &controllers_[0] && !map;
			if (map != &map_ && !isUnused)
				return false;
		}
		return true;
	}

	BoneAnimation::BoneAnimation(Node& root, Node& bone, Node& holder, Way way) :
		root_(root), bone_(bone), holder_(holder), way_(way)
	{
		manager_.At<void*>(engine::kController_Target) = &root;
		manager_.At<void*>(engine::kController_Next) = &fromRoot_;
		root.At<void*>(engine::kNiObjectNET_Controllers) = &manager_;

		targets_[0] = &holder;
		targets_[2] = way == Way::kFromTheRoot ? &bone : nullptr;
		targets_[3] = &root;
		fromRoot_.At<void*>(engine::kController_Target) = &root;
		fromRoot_.At<void**>(engine::kMultiTarget_Targets) = targets_;
		fromRoot_.At<uint16_t>(engine::kMultiTarget_Count) = 4;

		other_.At<void*>(engine::kController_Target) = &bone;
		other_.At<void*>(engine::kController_Next) = &onBone_;
		onBone_.At<void*>(engine::kController_Target) = way == Way::kOnTheBone ? &bone : nullptr;
		bone.At<void*>(engine::kNiObjectNET_Controllers) = &other_;
	}

	void* BoneAnimation::MovedBone() const
	{
		return way_ == Way::kOnTheBone ? onBone_.At<void*>(engine::kController_Target) : targets_[2];
	}

	void BoneAnimation::Write(float forward)
	{
		engine::At<float>(MovedBone(), engine::kNiAVObject_LocalPosition + sizeof(float)) = forward;
	}

	bool BoneAnimation::IsUntouched() const
	{
		return MovedBone() == &bone_ && targets_[0] == &holder_ && targets_[3] == &root_;
	}

	bool BoneAnimation::IsOtherControllerUntouched() const
	{
		return other_.At<void*>(engine::kController_Target) == &bone_;
	}

	void BoneAnimation::AddController()
	{
		added_.At<void*>(engine::kController_Target) = &bone_;
		onBone_.At<void*>(engine::kController_Next) = &added_;
	}

	void BoneAnimation::RemoveAddedController()
	{
		onBone_.At<void*>(engine::kController_Next) = nullptr;
	}

	bool BoneAnimation::IsAddedControllerUntouched() const
	{
		return added_.At<void*>(engine::kController_Target) == &bone_;
	}
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The game's animations, as far as they do something to a screen. An animation doesn't write into the 3D itself: it has
// controllers for that, small objects that know their target. The plugin gives some of them another target. So the
// animations here do what the game's do: they write to wherever their controller points now, in every frame.
#pragma once

#include "engine/picture_place.h"
#include "model.h"

#include <array>

namespace made_up_game
{
	// Changes how much a part shines.
	class LightAnimation
	{
	public:
		explicit LightAnimation(Material& material);

		void Write(float light);

		// Whether it writes into the material itself, as the game made it.
		bool IsUntouched() const { return Target() == &material_; }

	private:
		void* Target() const { return controller_.At<void*>(engine::kController_Target); }

		Material& material_;
		NiObject controller_{engine::kVtbl_NiMaterialColorController};
	};

	// Fades a part in and out.
	class FadeAnimation
	{
	public:
		explicit FadeAnimation(Material& material);

		void Write(float alpha);

		// Whether it writes into the material itself, as the game made it.
		bool IsUntouched() const { return Target() == &material_; }

	private:
		void* Target() const { return controller_.At<void*>(engine::kController_Target); }

		Material& material_;
		NiObject controller_{engine::kVtbl_NiAlphaController};
	};

	// Where a picture lies on its part, and the animation that moves, turns and stretches it: five controllers, one for
	// each number of the place, which write into the "map" of the part's texturing property.
	class MovingPicture
	{
	public:
		// The first controller finds its map only when it is first needed, as in the game.
		MovingPicture();

		// The property for a part.
		NiObject& Texturing() { return texturing_; }

		void Write(const engine::Placement& placement);

		// Where the picture is seen.
		const engine::Placement& Seen() const { return seen_.placement; }

		// Whether all controllers write into the real map, as the game made it.
		bool IsUntouched() const;

		// The part never had an animation; or there is one, but the map has no place that could be moved.
		void RemoveControllers() { texturing_.At<void*>(engine::kNiObjectNET_Controllers) = nullptr; }
		void RemovePlace() { map_.At<void*>(engine::kTextureMap_Transform) = nullptr; }

	private:
		static constexpr int kNumbers = 5;

		NiObject texturing_{engine::kVtbl_NiTexturingProperty};
		GameObject map_;
		void* maps_[1] = {&map_};
		engine::TextureTransform seen_ = {};
		std::array<GameObject, kNumbers> controllers_;
	};

	// Moves a bone. In the game one controller at the root of the skeleton moves all bones (its targets are in a list);
	// some models have a controller for each bone instead.
	class BoneAnimation
	{
	public:
		enum class Way
		{
			kFromTheRoot,
			kOnTheBone
		};

		// root: of the model; other, holder: bones that the animation has as well, but doesn't move here.
		BoneAnimation(Node& root, Node& bone, Node& holder, Way way);

		// How far in front of the bone above it the bone is.
		void Write(float forward);

		// Whether it moves the bone itself, and the others are as they were.
		bool IsUntouched() const;

		// A controller of another kind hangs on the bone too, and nobody has any business with it.
		bool IsOtherControllerUntouched() const;

		// The game adds one more that moves the bone.
		void AddController();
		void RemoveAddedController();
		bool IsAddedControllerUntouched() const;

	private:
		void* MovedBone() const;

		Node& root_;
		Node& bone_;
		Node& holder_;
		Way way_;
		void* targets_[4] = {};
		NiObject manager_{engine::kVtbl_NiControllerManager};
		NiObject fromRoot_{engine::kVtbl_NiMultiTargetTransformController};
		NiObject onBone_{engine::kVtbl_NiTransformController};
		NiObject added_{engine::kVtbl_NiTransformController};
		NiObject other_{engine::kVtbl_NiTextureTransformController};
	};
}

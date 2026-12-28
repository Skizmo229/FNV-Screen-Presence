// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Takes something that the game's animations move out of their hands. An animation works through controllers: small
// objects, each of which writes into its target, such as a bone or a material. Here such controllers get a copy of the
// target, the stand-in, to write into. The game goes on as before, but what is seen of it is up to us: whoever has the
// stand-in reads there what the animations want, and writes into the real target what is to be seen. Nothing of the
// game's code is changed.
//
// ControllerStandIn is the mechanism; LightStandIn, FadeStandIn and BoneStandIn are the uses of it. picture_place.h
// does the same for the place of a picture. Every function is guarded, and does nothing when nothing is taken.
//
// Such an object may never be destroyed: if the game has copied a controller in the meantime, the copy still writes
// into the stand-in. Whoever is done with one keeps it and uses it for the next target.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine
{
	class ControllerStandIn
	{
	public:
		// Copies this object, which is so large, and lets its controllers of that class write into the copy from now
		// on. False if it has none. The object is held, so it stays as long as it is taken.
		bool Take(void* object, size_t size, uint32_t controllerClass);

		// Does the same with controllers that the game has added since. To be called now and then.
		void TakeNewControllers();

		// The controllers write into the real object again. It keeps what it shows now until they do.
		void GiveBack();

		// The object of the game that is taken; null if there is none.
		void* Real() const { return real_; }

		// What the animations want: an object of the same class as the real one.
		const void* Wanted() const { return copy_; }

	private:
		int Redirect(void* from, void* to);

		uint8_t copy_[0xC0] = {};       // large enough for a NiNode
		uint32_t controllerClass_ = 0;  // a virtual table
		void* real_ = nullptr;
	};

	// How much something shines: red, green, blue.
	using Light = std::array<float, 3>;

	// The light in a material (MaterialOf in scene.h).
	Light LightIn(const void* material);

	// Stands in for a material whose light the animations change.
	class LightStandIn
	{
	public:
		bool Take(void* material);
		void TakeNewControllers() { material_.TakeNewControllers(); }

		// See ControllerStandIn::GiveBack; to leave the light as the game wants it, call ShowWanted before.
		void GiveBack() { material_.GiveBack(); }

		bool IsTaken() const { return material_.Real() != nullptr; }
		void* Real() const { return material_.Real(); }

		// The light that the animations want.
		Light Wanted() const { return LightIn(material_.Wanted()); }

		// Shows this light.
		void Show(const Light& light);
		void ShowWanted() { Show(Wanted()); }

	private:
		ControllerStandIn material_;
	};

	// Stands in for a material that the animations fade in and out. The same material can have a LightStandIn as well.
	class FadeStandIn
	{
	public:
		bool Take(void* material);
		void TakeNewControllers() { material_.TakeNewControllers(); }

		// See ControllerStandIn::GiveBack; to leave it as the game wants it, call ShowWanted before.
		void GiveBack() { material_.GiveBack(); }

		void* Real() const { return material_.Real(); }

		// How much of the part the animations want to be seen: 0 = nothing, 1 or more = all of it.
		float Wanted() const;

		// Shows so much of it.
		void Show(float alpha);
		void ShowWanted() { Show(Wanted()); }

	private:
		ControllerStandIn material_;
	};

	// Where a bone is, seen from the one that it hangs on, and its size.
	struct BonePlace
	{
		float x;
		float y;
		float z;
		float scale;
	};

	// The place of a bone.
	BonePlace PlaceOf(const void* bone);

	// Where the bone with the glass of a robot is in all its animations but the one for its death. Measured.
	constexpr BonePlace kRobotGlassPlace = {0.443f, 33, 21.305f, 1};

	// Stands in for a bone that the animations move.
	class BoneStandIn
	{
	public:
		bool Take(void* bone);
		void TakeNewControllers() { bone_.TakeNewControllers(); }

		// See ControllerStandIn::GiveBack; to leave the bone where the game wants it, call ShowWanted before.
		void GiveBack() { bone_.GiveBack(); }

		bool IsTaken() const { return bone_.Real() != nullptr; }

		// The place that the animations want.
		BonePlace Wanted() const { return PlaceOf(bone_.Wanted()); }

		// Puts the bone there.
		void Show(const BonePlace& place);
		void ShowWanted() { Show(Wanted()); }

	private:
		ControllerStandIn bone_;
	};
}

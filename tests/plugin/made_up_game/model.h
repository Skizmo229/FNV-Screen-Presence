// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The pieces of a 3D model: nodes that hold others together, parts that are drawn, and what says how a part looks.
#pragma once

#include "game_object.h"
#include "graphics.h"

#include <initializer_list>
#include <vector>

namespace made_up_game
{
	// A node, or a bone. Its name is kept as a pointer: it has to be a constant.
	class Node : public NiObject
	{
	public:
		explicit Node(const char* name, uint32_t virtualTable = engine::kVtbl_NiNode);

		void SetName(const char* name) { At<const char*>(engine::kNiObjectNET_Name) = name; }

		// What hangs on it. Null is a gap in the list, as the game leaves some.
		void SetChildren(std::initializer_list<NiObject*> children);

	private:
		std::vector<void*> children_;
	};

	// The root of the 3D of a reference: from here the game, and the plugin, find to whom a part belongs.
	class ModelRoot : public Node
	{
	public:
		explicit ModelRoot(const GameObject& owner);
	};

	// Says how much a part shines and how transparent it is.
	class Material : public NiObject
	{
	public:
		Material() : NiObject(engine::kVtbl_NiMaterialProperty) {}

		// Red, green and blue are always the same here.
		float Light() const { return At<float>(engine::kMaterial_Light); }
		void SetLight(float light);

		void SetAlpha(float alpha) { At<float>(engine::kMaterial_Alpha) = alpha; }
		float Alpha() const { return At<float>(engine::kMaterial_Alpha); }
	};

	// Holds the texture that is on a part.
	class PictureShader : public NiObject
	{
	public:
		PictureShader() : NiObject(engine::kVtbl_BSShaderNoLightingProperty) {}

		NiObject* Texture() const { return At<NiObject*>(engine::kShader_Texture); }

		// Puts another texture there, as a script of the game does. This counts who holds the textures.
		void SetTexture(NiObject& texture);

		// As when the part is deleted. The texture isn't held any more.
		void DropTexture();

		// What is seen on the part.
		IDirect3DTexture9* Shown() const;

		// The game looks at the texture anew before it draws the part the next time.
		bool IsMarkedAsChanged() const { return At<uint32_t>(engine::kShader_LastRenderPass) == 0; }
	};

	// A part that is drawn. It stands upright and looks to the north.
	class Part : public NiObject
	{
	public:
		explicit Part(const char* name);

		void SetName(const char* name) { At<const char*>(engine::kNiObjectNET_Name) = name; }
		void SetShader(NiObject* shader) { At<void*>(engine::kGeometry_Shader) = shader; }
		void SetMaterial(NiObject* material) { At<void*>(engine::kGeometry_Material) = material; }
		void SetTexturing(NiObject* texturing) { At<void*>(engine::kGeometry_Texturing) = texturing; }

		// Where it is in the world.
		void MoveTo(float east, float north = 0, float up = 0);

		// Turns it around its upright axis, to its left.
		void TurnLeft(double degrees);

		uint32_t& Flags() { return At<uint32_t>(engine::kNiAVObject_Flags); }
		bool IsHidden() { return (Flags() & engine::kNiAVObjectFlag_Hidden) != 0; }
	};
}

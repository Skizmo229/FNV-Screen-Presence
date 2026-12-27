// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See model.h.
#include "model.h"

#include <cmath>

namespace
{
	constexpr double kDegrees = 57.29578;  // in a radian
	constexpr uint32_t kSomeRenderPass = 7;

	IDirect3DTexture9* PictureOf(const made_up_game::NiObject* texture)
	{
		const void* data = texture->At<void*>(engine::kTexture_Data);
		return engine::At<IDirect3DTexture9*>(data, engine::kTextureData_Picture);
	}
}

namespace made_up_game
{
	Node::Node(const char* name, uint32_t virtualTable) : NiObject(virtualTable)
	{
		SetName(name);
	}

	void Node::SetChildren(std::initializer_list<NiObject*> children)
	{
		children_.assign(children.begin(), children.end());
		for (NiObject* child : children)
		{
			if (child)
				child->At<void*>(engine::kNiAVObject_Parent) = this;
		}
		At<void**>(engine::kNiNode_Children) = children_.data();
		At<uint16_t>(engine::kNiNode_ChildrenEnd) = static_cast<uint16_t>(children_.size());
	}

	ModelRoot::ModelRoot(const GameObject& owner) : Node("Scene Root", engine::kVtbl_BSFadeNode)
	{
		At<const void*>(engine::kFadeNode_Owner) = &owner;
	}

	void Material::SetLight(float light)
	{
		for (int colour = 0; colour < 3; ++colour)
			At<float>(engine::kMaterial_Light + colour * sizeof(float)) = light;
	}

	void PictureShader::SetTexture(NiObject& texture)
	{
		DropTexture();
		At<NiObject*>(engine::kShader_Texture) = &texture;
		++texture.Holders();
		At<uint32_t>(engine::kShader_LastRenderPass) = kSomeRenderPass;
	}

	void PictureShader::DropTexture()
	{
		if (NiObject* texture = Texture())
			engine::LetGo(texture);
		At<void*>(engine::kShader_Texture) = nullptr;
	}

	IDirect3DTexture9* PictureShader::Shown() const
	{
		return PictureOf(Texture());
	}

	Part::Part(const char* name) : NiObject(engine::kVtbl_NiTriStrips)
	{
		SetName(name);
		TurnLeft(0);
		At<float>(engine::kNiAVObject_WorldScale) = 1;
	}

	void Part::MoveTo(float east, float north, float up)
	{
		float* position = &At<float>(engine::kNiAVObject_WorldPosition);
		position[0] = east;
		position[1] = north;
		position[2] = up;
	}

	void Part::TurnLeft(double degrees)
	{
		const float cosine = static_cast<float>(cos(degrees / kDegrees));
		const float sine = static_cast<float>(sin(degrees / kDegrees));
		float* rows = &At<float>(engine::kNiAVObject_WorldRotation);
		rows[0] = cosine;
		rows[1] = -sine;
		rows[3] = sine;
		rows[4] = cosine;
		rows[8] = 1;
	}
}

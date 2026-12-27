// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See scene.h.
#include "scene.h"

#include "textures.h"

#include <algorithm>
#include <cstring>

namespace
{
	using namespace engine;

	constexpr float kLeastLight = 0.004f;  // a part that shines less is off

	const char* NameOf(const void* object)
	{
		return At<const char*>(object, kNiObjectNET_Name);
	}

	void* GeometryOf(void* leaf)
	{
		return Virtual<void*>(leaf, kSlot_NiObject_AsGeometry);
	}

	bool BeginsLikeOneOf(const char* name, NameList beginnings)
	{
		return name && std::any_of(beginnings.begin(), beginnings.end(), [name](const char* beginning) {
			return !strncmp(name, beginning, strlen(beginning));
		});
	}
}

void* engine::RootOf(const void* ref)
{
	const void* renderState = ref ? At<void*>(ref, kRef_RenderState) : nullptr;
	return renderState ? At<void*>(renderState, kRenderState_Root) : nullptr;
}

int engine::PushChildren(void* node, void* (&waiting)[kMostWaiting], int count)
{
	void** children = At<void**>(node, kNiNode_Children);
	if (!children)
		return count;
	for (int i = At<uint16_t>(node, kNiNode_ChildrenEnd) - 1; i >= 0 && count < kMostWaiting; --i)
	{
		if (children[i])
			waiting[count++] = children[i];
	}
	return count;
}

int engine::PartsNamed(const void* ref, NameList names, void** parts, int most)
{
	int count = 0;
	VisitLeaves(ref, [&](void* leaf) {
		if (count < most && BeginsLikeOneOf(NameOf(leaf), names) && GeometryOf(leaf))
			parts[count++] = leaf;
		return count >= most;
	});
	return count;
}

void* engine::GlassOf(const void* ref)
{
	void* glass = nullptr;
	VisitLeaves(ref, [&glass](void* leaf) {
		const char* name = NameOf(leaf);
		if (name && !strcmp(name, kPart_RobotGlass))
			glass = GeometryOf(leaf);
		return glass != nullptr;
	});
	return glass;
}

void* engine::ParentNamed(const void* part, const char* name, int mostSteps)
{
	void* parent = At<void*>(part, kNiAVObject_Parent);
	for (int step = 0; parent && step < mostSteps; ++step)
	{
		const char* itsName = NameOf(parent);
		if (itsName && !strcmp(itsName, name))
			return parent;
		parent = At<void*>(parent, kNiAVObject_Parent);
	}
	return nullptr;
}

void* engine::PictureShaderOf(const void* part)
{
	return part ? OnlyIf(At<void*>(part, kGeometry_Shader), kVtbl_BSShaderNoLightingProperty) : nullptr;
}

void* engine::MaterialOf(const void* part)
{
	return part ? OnlyIf(At<void*>(part, kGeometry_Material), kVtbl_NiMaterialProperty) : nullptr;
}

void* engine::TexturingOf(const void* part)
{
	return part ? OnlyIf(At<void*>(part, kGeometry_Texturing), kVtbl_NiTexturingProperty) : nullptr;
}

bool engine::ShowsPicture(const void* part, const char* file)
{
	const char* path = PathOf(TextureOn(PictureShaderOf(part)));
	return path && EndsLike(path, file);
}

bool engine::PartIsLit(const void* ref, const char* name)
{
	return Guarded(false, [=] {
		bool lit = false;
		VisitLeaves(ref, [&lit, name](void* leaf) {
			const char* itsName = NameOf(leaf);
			if (!itsName || _strnicmp(itsName, name, strlen(name)))
				return false;
			const void* part = GeometryOf(leaf);
			const void* material = part ? At<void*>(part, kGeometry_Material) : nullptr;
			lit = material && At<float>(material, kMaterial_Light) > kLeastLight;
			return lit;
		});
		return lit;
	});
}

float engine::VisibilityOf(const void* ref, const char* file)
{
	float most = -1;
	Guarded([&] {
		VisitLeaves(ref, [&most, file](void* leaf) {
			const void* part = GeometryOf(leaf);
			const void* material = part ? At<void*>(part, kGeometry_Material) : nullptr;
			if (material && ShowsPicture(part, file) && At<float>(material, kMaterial_Alpha) > most)
				most = (std::max)(0.0f, At<float>(material, kMaterial_Alpha));
			return false;
		});
	});
	return most;
}

void engine::SetHidden(void* part, bool hidden)
{
	uint32_t& flags = At<uint32_t>(part, kNiAVObject_Flags);
	if (((flags & kNiAVObjectFlag_Hidden) != 0) != hidden)
		flags ^= kNiAVObjectFlag_Hidden;
}

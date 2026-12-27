// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See game_object.h.
#include "game_object.h"

#include <utility>

namespace
{
	int g_freed = 0;

	// The functions of the virtual tables.
	void* __fastcall Free(void*)
	{
		++g_freed;
		return nullptr;
	}
	void* __fastcall Itself(void* object)
	{
		return object;
	}
	void* __fastcall Null(void*)
	{
		return nullptr;
	}

	enum class Kind
	{
		kNode,
		kGeometry,
		kOther
	};

	void MakeClass(uint32_t virtualTable, Kind kind)
	{
		const void** slots = reinterpret_cast<const void**>(virtualTable);
		slots[engine::kSlot_NiObject_Free] = Free;
		slots[engine::kSlot_NiObject_AsNode] = kind == Kind::kNode ? Itself : Null;
		slots[engine::kSlot_NiObject_AsGeometry] = kind == Kind::kGeometry ? Itself : Null;
	}
}

void made_up_game::MakeClasses()
{
	MakeClass(engine::kVtbl_BSFadeNode, Kind::kNode);
	MakeClass(engine::kVtbl_NiNode, Kind::kNode);
	MakeClass(engine::kVtbl_NiTriStrips, Kind::kGeometry);
	MakeClass(engine::kVtbl_BSShaderNoLightingProperty, Kind::kOther);
	MakeClass(engine::kVtbl_NiMaterialProperty, Kind::kOther);
	MakeClass(engine::kVtbl_NiTexturingProperty, Kind::kOther);
	MakeClass(engine::kVtbl_NiSourceTexture, Kind::kOther);
}

int made_up_game::TakeFreedObjects()
{
	return std::exchange(g_freed, 0);
}

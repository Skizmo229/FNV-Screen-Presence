// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Walks through the 3D of a robot or a screen: finds the glass of a robot, parts by their names, and the shader,
// material and texturing property of a part.
//
// A model is a tree. Its inner nodes only hold others together; its leaves are the parts that are drawn
// ("geometries"). Only PartIsLit and VisibilityOf are guarded; the others belong into a guarded function of the
// caller. The references may be null, and their 3D not loaded: then nothing is found.
#pragma once

#include "game_data.h"
#include "memory.h"

namespace engine
{
	// The root of a reference's 3D; null while it isn't loaded.
	void* RootOf(const void* ref);

	// How far a walk through a model goes, in case it is broken: so many nodes and parts are looked at, and so many
	// may be waiting for their turn.
	constexpr int kMostObjects = 2000;
	constexpr int kMostWaiting = 256;

	// Puts the children of a node on the stack of what is still to be visited, the first one on top. Returns the new
	// number of objects there.
	int PushChildren(void* node, void* (&waiting)[kMostWaiting], int count);

	// Calls visit(void* leaf) for every leaf of a reference's 3D, in the order of the model, until it returns true.
	template <typename Visitor>
	void VisitLeaves(const void* ref, Visitor visit)
	{
		void* waiting[kMostWaiting];
		int count = 0;
		if (void* root = RootOf(ref))
			waiting[count++] = root;
		for (int seen = 1; count && seen < kMostObjects; ++seen)
		{
			void* object = waiting[--count];
			if (void* node = Virtual<void*>(object, kSlot_NiObject_AsNode))
				count = PushChildren(node, waiting, count);
			else if (visit(object))
				return;
		}
	}

	// The parts whose names begin like one of these. Writes them to parts and returns how many there are, at most so
	// many.
	int PartsNamed(const void* ref, NameList names, void** parts, int most);

	// The glass of a robot: the part with the picture on its screen. Null if it has no such screen.
	void* GlassOf(const void* ref);

	// The bone, or another node above a part, with this name, at most so many steps up; null if there is none.
	void* ParentNamed(const void* part, const char* name, int mostSteps);

	// The shader that holds the picture on a part; null for null, and if the part has another kind of shader.
	void* PictureShaderOf(const void* part);

	// The material of a part: how much it shines, how transparent it is.
	void* MaterialOf(const void* part);

	// The property that says how the picture lies on a part.
	void* TexturingOf(const void* part);

	// Whether a part shows the picture from this file (the name, or the end of the path).
	bool ShowsPicture(const void* part, const char* file);

	// Whether a part whose name begins like this shines. The game's animations switch the dam's screens on in that way.
	// Upper and lower case are the same here.
	bool PartIsLit(const void* ref, const char* name);

	// How much of the picture from this file is to be seen on a big screen, 0 to 1; negative if none of its parts has
	// it. The parts can't be told by their names, see kParts_BigScreenPictures.
	float VisibilityOf(const void* ref, const char* file);

	// Hides a part, or shows it again.
	void SetHidden(void* part, bool hidden);
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See wrong_faces.h.
#include "wrong_faces.h"

#include "../engine/memory.h"
#include "../engine/references.h"
#include "../engine/scene.h"
#include "../engine/textures.h"
#include "../util/log.h"
#include "face_changes.h"
#include "face_names.h"
#include "pulse_scramble.h"

#include <algorithm>
#include <cstring>

namespace
{
	constexpr char kVictorsFace[] = "victor";
	constexpr int kMostTries = 4;           // so often a robot is covered within this time, and then no more: a script
	constexpr double kTriesSeconds = 10;    // puts Victor back each time
}

bool WrongFaces::AreOn(engine::IdList robots)
{
	return std::any_of(robots.begin(), robots.end(), [](uint32_t robot) {
		Screen screen = {};
		return LookAt(robot, screen) && screen.showsVictor;
	});
}

// False if it isn't here, or has no screen with a texture.
bool WrongFaces::LookAt(uint32_t robot, Screen& screen)
{
	return engine::Guarded(false, [robot, &screen] {
		void* ref = engine::LoadedHere(robot);
		void* shader = ref ? engine::PictureShaderOf(engine::GlassOf(ref)) : nullptr;
		const void* texture = engine::TextureOn(shader);
		if (!texture)
			return false;
		const char* path = engine::PathIfLoaded(texture);
		FaceName name;
		const bool showsVictor = path && ReadFaceName(path, name) && !strcmp(name.text, kVictorsFace);
		screen = {ref, shader, texture, showsVictor};
		return true;
	});
}

void WrongFaces::Cover(engine::IdList robots, const OwnFace& face, double now)
{
	for (uint32_t robot : robots)
		CoverOne(robot, face, now);
}

void WrongFaces::CoverOne(uint32_t robot, const OwnFace& face, double now)
{
	if (g_faceChanges.IsChanging(robot) || g_pulseScramble.Covers(robot))
		return;  // there is snow over what we have put there
	Screen screen = {};
	if (!LookAt(robot, screen))
	{
		Forget(robot);
		return;
	}
	if (Covered* covered = Find(robot))
	{
		if (covered->ref == screen.ref && covered->copy->Is(screen.texture))
		{
			covered->copy->SetPicture(face.picture);
			return;
		}
		Forget(robot);  // the game has loaded it again, or a script has given it another picture
	}
	if (!screen.showsVictor)
		return;
	engine::TextureCopy* copy = copies_.Find(screen.texture);
	if (copy)  // it was out of reach for a while, and still has it
		copy->UseAgain();
	else if (!IsWorthATry(robot, face, now))
		return;
	else
	{
		copy = &copies_.TakeFree();
		copy->PutOn(screen.shader);
	}
	copy->SetPicture(face.picture);
	covered_.push_back({robot, screen.ref, copy});
}

// Whether to cover Victor's picture on this robot, or to leave it alone from now on. Says so in the log.
bool WrongFaces::IsWorthATry(uint32_t robot, const OwnFace& face, double now)
{
	const auto isIt = [robot](const Tries& tries) { return tries.robot == robot; };
	auto tries = std::find_if(tries_.begin(), tries_.end(), isIt);
	if (tries == tries_.end())
		tries = tries_.insert(tries_.end(), {robot, now, 0});
	if (tries->count > kMostTries)
		return false;
	if (now - tries->since > kTriesSeconds)
		*tries = {robot, now, 0};
	++tries->count;
	if (tries->count == 1)
		Log("%s: %08X has Victor's picture on its screen, from another mod: it gets its own face", face.who, robot);
	else if (tries->count > kMostTries)
		Log("%s: %08X gets Victor's picture again and again: it keeps it", face.who, robot);
	return tries->count <= kMostTries;
}

WrongFaces::Covered* WrongFaces::Find(uint32_t robot)
{
	const auto isIt = [robot](const Covered& covered) { return covered.robot == robot; };
	const auto found = std::find_if(covered_.begin(), covered_.end(), isIt);
	return found == covered_.end() ? nullptr : &*found;
}

void WrongFaces::Forget(uint32_t robot)
{
	if (Covered* covered = Find(robot))
	{
		covered->copy->TakeOff(covered->robot, covered->ref);
		covered_.erase(covered_.begin() + (covered - covered_.data()));
	}
}

void WrongFaces::Leave()
{
	for (const Covered& covered : covered_)
		covered.copy->TakeOff(covered.robot, covered.ref);
	covered_.clear();
	tries_.clear();
}

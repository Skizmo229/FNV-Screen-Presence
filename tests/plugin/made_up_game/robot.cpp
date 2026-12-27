// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See robot.h.
#include "robot.h"

#include <cstring>

namespace
{
	constexpr uint8_t kDeleted = 0xDD;  // what a debugging heap writes over memory that isn't used any more
}

namespace made_up_game
{
	Robot::Robot(uint32_t id, GameObject& room, GameTexture* picture) : actor(id, room)
	{
		root.SetChildren({nullptr, &bone, nullptr});
		bone.SetChildren({&holder, nullptr});
		holder.SetChildren({&glass});
		actor.SetModel(&root);
		glass.SetShader(&shader);
		material.SetLight(engine::kRobotGlassLight);
		if (picture)
			shader.SetTexture(*picture);
	}

	void Robot::MoveTo(float east, float north)
	{
		actor.MoveTo(east, north);
		glass.MoveTo(east, north);
	}

	void Robot::DestroyModel()
	{
		shader.DropTexture();
		memset(shader.bytes, kDeleted, sizeof(shader.bytes));
		memset(glass.bytes, kDeleted, sizeof(glass.bytes));
	}
}

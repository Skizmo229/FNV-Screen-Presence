// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// A Securitron: an actor with a 3D model, of which there is only the way from its root to the glass of its screen, and
// what a robot's animations do to that glass.
#pragma once

#include "animations.h"
#include "engine/game_data.h"
#include "graphics.h"
#include "model.h"
#include "references.h"

namespace made_up_game
{
	class Robot
	{
	public:
		// picture: on its screen; it can also come later.
		Robot(uint32_t id, GameObject& room, GameTexture* picture = nullptr);

		// Puts the robot and its glass there. It looks to the north.
		void MoveTo(float east, float north = 0);

		// The game deletes the 3D: what was there is overwritten, and may not be touched any more.
		void DestroyModel();

		// The game can't reach the 3D any more, but it is still drawn somewhere; or it is back.
		void LoseModel() { actor.SetModel(nullptr); }
		void FindModel() { actor.SetModel(&root); }

		Actor actor;
		ModelRoot root{actor};
		Node bone{engine::kBone_RobotGlass};  // the glass hangs on it
		Node holder{"Screen01Root"};
		Part glass{engine::kPart_RobotGlass};
		PictureShader shader;

		// What the animations change. A robot has them only once they are given to its glass:
		// glass.SetMaterial(&material) and glass.SetTexturing(&picturePlace.Texturing()).
		Material material;
		LightAnimation light{material};
		MovingPicture picturePlace;
	};
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Robots whose screens have been hit: the game counts how much of a screen is left (engine/actors.h), and the glass
// breaks accordingly (glass/cracks.h). It is whole again when the game has repaired the robot, and is still broken after
// a save has been loaded. Nothing has to be stored for that. The army's robots repair themselves, 2 % in a second: their
// glass stays as broken as it was at its worst until hardly anything is missing, and then it is whole.
//
// A face that is drawn live gets its cracks where the glass is put in front of it. The others share their pictures, so
// each of them with a broken screen gets a texture of its own here: the shared picture with its cracks. Everything here
// is for the game's thread.
#pragma once

#include "../glass/cracks.h"
#include "../screens/screen_texture.h"
#include "../util/shuffle_bag.h"

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

class CrackedScreens
{
public:
	// Which cracks the screen of this robot has when so much of it is left, 0 to 1. The first time it is broken, it is
	// decided how the cracks run; that stays so.
	crt_glass::CrackLook LookOf(uint32_t robot, double condition);

	// The same, as it was said last.
	crt_glass::CrackLook KnownLookOf(uint32_t robot) const;

	// What a picture is for: a robot can have one for each at the same time.
	enum class Use
	{
		kFace,
		kSnow
	};

	// A shared picture with the cracks of this robot; the picture itself if its glass is whole, or as long as the
	// cracks aren't ready. moves: it changes though it is still the same texture, 12.5 times a second.
	IDirect3DTexture9* Show(uint32_t robot, Use use, IDirect3DTexture9* picture, bool moves, double now);

	// Whoever may have such a texture on a robot's screen says so in every frame, or it is given back.
	void Keep(uint32_t robot, Use use);

	// Every frame, when the robots have had their turn.
	void EndFrame();

	// Another game: gives back the textures. The robots keep the way in which they break; how badly, that game says.
	void Leave();

private:
	struct Broken
	{
		int pattern;
		int stage;
	};

	// The texture of a robot.
	struct Screen
	{
		uint32_t robot;
		Use use;
		std::unique_ptr<ScreenTexture> texture;
		const IDirect3DTexture9* shows = nullptr;  // which picture is in it, and with which cracks
		crt_glass::CrackLook look;
		std::shared_ptr<const crt_glass::Cracks> cracks;  // those that it needed last
		long long step = 0;                        // and from which moment
		int unusedFrames = 0;
	};

	Screen& ScreenOf(uint32_t robot, Use use);
	bool Compose(IDirect3DTexture9* picture, const crt_glass::Cracks& cracks, ScreenTexture& texture);

	std::map<uint32_t, Broken> broken_;
	ShuffleBag patterns_;
	std::vector<Screen> screens_;
	std::vector<uint8_t> points_;
	int composed_ = 0;               // in this frame
	int wholeFrames_ = 0;            // so long no robot here has had a broken screen
};

extern CrackedScreens& g_crackedScreens;

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The copies of the game's textures (engine/texture_copy.h) with which robots of a group, and those that get another
// face, have pictures of their own. The game may hold on to one for longer than its robot has it, so they are kept here
// and used again.
#pragma once

#include "../engine/texture_copy.h"

#include <memory>
#include <vector>

class TextureCopies
{
public:
	// The copy that is this texture object of the game's; null if it is none of these.
	engine::TextureCopy* Find(const void* texture) const;

	// One that nobody uses.
	engine::TextureCopy& TakeFree();

	// Now and then: lets go of what the game has let go of.
	void Clean();

private:
	std::vector<std::unique_ptr<engine::TextureCopy>> copies_;
};

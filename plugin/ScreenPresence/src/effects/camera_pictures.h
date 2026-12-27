// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Keeps the pictures on the small screens beside Mr. House in their places. The game's animations of his console
// switch the cameras there by moving, turning and stretching the pictures on the glass, and not exactly: strips of the
// views next to them come in. The cameras of this mod (screens/security_cameras.h) switch by themselves, so while they
// are on, each picture stays exactly on its own view.
#pragma once

#include "../engine/picture_place.h"
#include "look_timer.h"
#include "stand_in_pool.h"

#include <cstddef>

class CameraPictures
{
public:
	// Every frame, before the game moves its animations on, as long as the pictures shall stay. now: in seconds.
	void Frame(double now);

	// The game moves its pictures again.
	void Leave();

	// How many pictures are kept in their places now.
	size_t Count() const { return places_.Count(); }

private:
	void Look();
	bool Has(const void* texturing) const;
	void Drop(size_t index);

	StandInPool<engine::PicturePlace> places_;
	LookTimer lookTimer_;
};

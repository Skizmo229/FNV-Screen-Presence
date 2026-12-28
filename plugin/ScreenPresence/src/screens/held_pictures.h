// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The three pictures that lie on top of each other on a big screen (see screen_keeper.h), and how much of each is seen.
//
// When one of a face's idles is over, the game shows "Connection Lost" until the next one runs, even if that is only
// for a moment. Here the animations get something of ours to write into, so that the pictures can stay as they were for
// that moment.
#pragma once

#include "../effects/look_timer.h"
#include "../effects/stand_in_pool.h"
#include "../engine/controller_stand_in.h"

class HeldPictures
{
public:
	// Once per frame. screen: the big screen that is on; null if there is none here. file: the picture of the face.
	void Frame(void* screen, const char* file, double now);

	// The game has everything back, as its animations want it.
	void Leave();

	// Whether the pictures are taken from the game. If they aren't, nothing can be held.
	bool AreTaken() const { return face_ != nullptr; }

	// How much of the face the animations want to be seen; more than 1 is possible. Only if they are taken.
	float FaceWanted() const;

	// Whether they want less of it than before: it fades, or is gone. Not if it has never been there.
	bool FaceFades() const;

	// Shows the pictures as the animations want them, or as they were while the whole face was seen.
	void Show(bool asTheyWere);

private:
	struct Picture
	{
		engine::FadeStandIn fade;
		float before = 0;  // how much of it was seen when the whole face was
	};

	void Look(const char* file);
	bool Has(const void* material) const;

	StandInPool<Picture> pictures_;
	Picture* face_ = nullptr;
	void* screen_ = nullptr;
	LookTimer lookTimer_;
};

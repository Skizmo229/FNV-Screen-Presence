// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What a hit does to a face: he squeezes his eyes shut, clenches his teeth, and his head jerks. A hard one takes as
// long as the slipping of the picture that comes with it, and his head is thrown to one side and back.
#pragma once

#include "../pose.h"

namespace face
{
// For so many drawings he feels it.
constexpr int kHitSteps = 5;
constexpr int kHardHitSteps = 10;

class Pain
{
public:
	// Something hits him. way: to which side his head jerks, -1 or 1. False if nothing comes of it, because he still
	// feels the last one.
	bool Hit(int way, bool hard);

	// It lasts for some drawings.
	bool IsFelt() const { return stepsLeft_ > 0; }

	// To which side his head jerked last; 1 before the first time.
	int Way() const { return way_; }

	// Changes the face as the pain does. speaks: he goes on with his line; a light hit leaves him his mouth then.
	void Show(Expression& expression, bool speaks, bool wearsHat) const;

	// Whether his head jerks in this drawing, and how far from where it is. To be asked once for each drawing.
	bool Jerks(Head& by);

	// One drawing has passed.
	void Pass();

private:
	int stepsLeft_ = 0;
	int jerksLeft_ = 0;
	int way_ = 1;
	bool isHard_ = false;
};
}

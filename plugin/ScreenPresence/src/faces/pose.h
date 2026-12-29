// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What one drawing of a face shows. The acting (acting/face_acting.h) decides it, and the drawing
// (drawing/face_drawing.h) makes a picture of it.
#pragma once

#include "face_limits.h"
#include "geometry.h"

#include <cstdint>
#include <vector>

namespace face
{
// Where a brow is: how far up, from kLowestBrow to kHighestBrow, and how far turned, from -kMostBrowTurn to that.
struct Brow
{
	int up = 0;
	int turn = 0;
};

// Both brows. The policeman and the soldier can't move theirs one by one: with them `left` is what they wear on their
// head, and `right` both brows.
struct Brows
{
	Brow left;
	Brow right;
};

// The parts of a face that show how he feels.
struct Expression
{
	int mouth = kMouthClosed;  // one of Mouth, plus kGrim without a smile
	int eyes = kEyesOpen;      // one of Eyes
	Brows brows;
};

// How he holds his head.
struct Head
{
	double leanDegrees = 0;  // to the right
	double right = 0;        // in points of the picture
	double down = 0;
};

// What hangs or sits loosely on him, and goes along with his movements a little later.
struct HangingParts
{
	int cigaretteDegrees = 0;     // how far his cigarette or cigar hangs down
	int hatJump = 0;              // how far up the policeman's hat or the soldier's helmet has jumped
	double strapDegrees[2] = {};  // how far the soldier's chin straps have swung
	double earringDegrees = 0;    // Jane's earrings, from the lean of her head
	double hairEndsDegrees = 0;   // how far the two ends of Marilyn's hair have swung, and her earrings with them
	double curlDegrees = 0;       // and her big curl
	double neckerchiefKnot = 0;   // how far the two ends of the knot are turned by his movements
	double neckerchiefFront = 0;  // how far its front is moved to the side by them
};

// Where the end of his cigarette was, evened out, at some moment.
struct TrailPoint
{
	double time;
	Point place;
};

// Smoke that rises from him, or steam.
struct SmokeSource
{
	Point from{};                   // the end of the cigarette or cigar; the mug
	std::vector<TrailPoint> trail;  // where that has been, the oldest first; empty: there is no smoke
	double secondsAhead = 0;        // how far its swaying is ahead of the time: no two robots have the same smoke
};

// What happens to the picture as a whole.
struct PictureState
{
	bool red = false;       // the colours of an alert
	int tearStep = -1;      // 0 to kTearSteps - 1 while the picture is torn because it changes its colour
	int offStep = -1;       // 0 to kOffSteps - 1 while the screen goes off, or on again
	double slip = 0;        // how badly the picture slips, from 0 to 1
	uint32_t slipSeed = 0;  // and in which way
};

// Everything that one drawing shows.
struct Pose
{
	double time = 0;  // when it is seen, in seconds: for what moves by itself, such as cloth in the wind
	Expression expression;
	Head head;
	HangingParts hanging;
	SmokeSource smoke;
	PictureState picture;
};
}

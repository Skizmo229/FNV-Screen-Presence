// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What hangs or sits loosely on a head moves on when the head stops, and swings until it rests: earrings, hair, a hat,
// chin straps, a neckerchief, a cigarette. Each of them is a weight on a spring that the movements of the head push.
#pragma once

#include "../pose.h"

namespace face
{
struct FaceFile;

struct Spring
{
	double at = 0;
	double speed = 0;

	// One drawing further. stiffness: how strongly it is pulled to its rest; damping: how soon it stops there; push:
	// how much faster it gets by the movement of the head.
	void Move(double stiffness, double damping, double rest, double push);
};

class SwingingParts
{
public:
	// How everything hangs in the next drawing. face: says what there is; head: how he holds his head; mouth: that
	// decides how his cigarette hangs; starts: he has just come into sight, and everything hangs still.
	HangingParts Next(const FaceFile& face, const Head& head, int mouth, double time, bool starts);

private:
	struct StrapSwing
	{
		Spring spring;
		Point hook[2]{};  // where that was in the last two drawings, from the usual place; the older one first
		bool isKnown = false;
	};

	double MoveEarrings(double turned, double right, double leanDegrees);
	void MoveHair(double turned, double right, double down, HangingParts& parts);
	int MoveHat(double down);
	void MoveStraps(const FaceFile& face, const Head& head, double time, HangingParts& parts);
	void MoveNeckerchief(double turned, double right, double down, HangingParts& parts);
	int MoveCigarette(const FaceFile& face, int mouth, double turned, double down);

	Head lastHead_;
	double lastAside_ = 0;  // how fast the head went to the side, and down
	double lastDown_ = 0;
	Spring earrings_;
	Spring hairEnds_;
	Spring curl_;
	Spring hat_;
	StrapSwing straps_[2];
	Spring knot_;
	Spring front_;
	Spring cigarette_;
};
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Tells which eyes a robot has now: the test draws its face with all the eyes there are, and looks which one is most
// like what is seen.
#pragma once

#include "face_artist.h"
#include "faces/face_limits.h"
#include "robot_kinds.h"
#include "shared/picture.h"

#include <initializer_list>
#include <map>
#include <vector>

// One more than face::Eyes has: shut because something hurts, with the brows of that.
constexpr int kEyesInPain = face::kEyesCount;

// How often which eyes were seen.
class EyesSeen
{
public:
	void Count(int eyes) { ++counts_[eyes]; }

	// How often one of these was seen. -1 = it couldn't be told.
	int Of(std::initializer_list<int> eyes) const;

	// Which were seen most often.
	int Most() const;

	// Says all of it. what: when that was.
	void Tell(const char* what) const;

private:
	std::map<int, int> counts_;
};

class EyeReader
{
public:
	EyeReader(FaceArtist& artist, const RobotKind& kind);

	// Which eyes are seen: one of face::Eyes, or kEyesInPain.
	int Read(const Picture& seen);

	// How much what was read last differs from them. More than 7: the picture is out of shape.
	double Unlikeness() const { return unlikeness_; }

	// The head may have moved further than usual, because of a hit: so many points more are searched.
	void SearchFurther(int points) { furtherPoints_ = points; }

private:
	RECT area_;
	std::vector<Picture> grey_;  // the face with each of the eyes
	std::vector<Picture> red_;   // the same in an alert
	int furtherPoints_ = 0;
	double unlikeness_ = 0;
};

// Whether these eyes are shut, usually or in pain; and whether they are at least on the way there.
bool AreShut(int eyes);
bool AreShutOrBlink(int eyes);

// The brows of a robot that something hurts.
face::Brows BrowsInPain();

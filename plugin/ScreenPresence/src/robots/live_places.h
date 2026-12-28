// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Which robots of a group are drawn live. There are only a few places for that: for those who talk, and for the one
// nearest to the player, also when it is silent. All others show finished drawings.
//
// A robot that talks keeps its place until its line is over, and one that dies until its screen has gone off.
#pragma once

#include "../faces/face_look.h"
#include "../faces/manners.h"
#include "grouped_robot.h"
#include "live_face.h"

#include <cstdint>
#include <string>

struct LivePlace
{
	LiveFace face;
	uint32_t robot = 0;           // whose it is; 0: nobody's
	bool isDrawn = false;         // there is a picture of that robot; until then it shows a finished drawing
	double usedAt = kLongAgo;     // when the robot got it, or talked last
	double keptUntil = kLongAgo;  // it can't be taken from the robot before that

	// So many seconds its smoke is ahead of the time of this face. It goes on where it was over the finished drawings.
	double smokeAhead = 0;
	bool isSmokeAligned = false;  // that has been worked out

	// The robot talks, or a voice has just been given to it, or its screen goes off.
	bool IsBusy(double now) const { return face.IsTalking() || now < keptUntil; }
};

class LivePlaces
{
public:
	static constexpr int kPlaces = 3;

	// Loads the face for the first place; the others are only made when they are needed. kind: for the log; manners:
	// how this kind of robot behaves. Both have to live as long as this.
	void Open(const std::wstring& faceFile, const face::FaceLook& look, const char* kind, const face::Manners& manners);

	// Gives back everything.
	void Close();

	// The place that is there all the time: it says whether the face can be used, and what is in its file.
	LiveFace& FirstFace() { return places_[0].face; }

	// The place of this robot; null if it has none.
	LivePlace* Of(uint32_t robot);

	// Gives a place to a robot that begins to talk: its own, or a free one, or that of a robot that is silent. Null if
	// too many talk at once.
	LivePlace* GiveToSpeaker(const GroupedRobot& robot, double now);

	// Now and then: gives a place to the nearest robot, and takes back those that aren't needed any more.
	void KeepNearest(GroupedRobots& robots, double now);

	// This robot is gone or doesn't need its place any more, whatever it does: also in the middle of a line.
	void TakeFrom(uint32_t robot);

	// Once per frame: gives back the memory of places that nobody has needed for a while.
	void CloseUnused(double now);

	// For the log: how many drawings have been shown since Open, and how long one took in the slowest place.
	int DrawingsShown() const;
	double MsPerDrawing() const;

	// All places, for a loop over them.
	LivePlace* begin() { return places_; }
	LivePlace* end() { return places_ + kPlaces; }

private:
	LivePlace* FindFree();
	LivePlace* FindForSpeaker(uint32_t robot, double now);
	LivePlace* FindForNearest(GroupedRobots& robots, const GroupedRobot* nearest, double now);
	void Give(LivePlace& place, const GroupedRobot& robot, double now);
	void OpenPlace(LivePlace& place);

	LivePlace places_[kPlaces];
	std::wstring faceFile_;
	face::FaceLook look_;
	const char* kind_ = "";
	const face::Manners* manners_ = &face::kFriendly;
};

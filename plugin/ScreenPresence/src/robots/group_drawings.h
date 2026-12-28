// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The finished drawings of a group of robots (finished_drawings.h), in three sets: calm, red for a fight, and
// suspicious. The calm ones are made when the first robot of the group comes into sight. The others are only made when
// a robot needs them, and given back when none has needed them for a while.
#pragma once

#include "../faces/face_look.h"
#include "finished_drawings.h"

#include <string>
#include <vector>

namespace face
{
	struct Manners;
}
struct GroupedRobot;

// The first drawings of the calm and of the red set: its usual face, and what it does while nothing happens.
enum UsualDrawing
{
	kLooksAhead,
	kEyesHalfShut,
	kEyesClosed,
	kLooksLeft,
	kLooksRight,
	kPassingMood,
	kUsualDrawings
};

// The set of a suspicious robot.
enum SuspiciousDrawing
{
	kNarrowsEyes,
	kPeersLeft,
	kPeersRight,
	kSuspiciousEyesClosed
};

// How many drawings there are of a picture that slips, each in another way.
constexpr int kSlipDrawings = 3;

// The drawing that a robot shows.
struct ChosenDrawing
{
	const FinishedDrawings* drawings;  // the set
	int number;                        // in that
	bool red;                          // which colours it has
};

class GroupDrawings
{
public:
	// Begins with the calm ones. manners: how this kind of robot looks; they have to live as long as this.
	void Start(const std::wstring& faceFile, const face::FaceLook& look, const face::Manners& manners);

	// Once per frame: makes one more texture of each set.
	void MakeTextures();

	// Whether the calm ones can be shown.
	bool AreReady() const { return calm_.AreReady(); }

	// Whether the red ones can be shown.
	bool IsRedReady() const { return red_.AreReady(); }

	// Which of them a robot shows that isn't drawn live and whose screen isn't off. Once they are ready; as long as the
	// red or the suspicious ones aren't, it is one of the calm ones.
	ChosenDrawing Choose(const GroupedRobot& robot) const;

	// The usual face, for a robot of which nothing else is known yet.
	IDirect3DTexture9* UsualTexture() const { return calm_.Texture(kLooksAhead); }

	// Once per frame: makes and gives back sets as the robots need them. True if one has been given back: then nobody
	// may hold its drawings any more.
	bool KeepNeeded(const std::vector<GroupedRobot>& robots, double now);

	// Once per frame, when that smoke is ready: gives smoke to one more drawing of each set.
	void LayStillSmoke(SmokeLoop& smoke);

	// Gives back everything.
	void Free();

private:
	bool GiveBackIfUnused(FinishedDrawings& set, double neededAt, double now);

	FinishedDrawings calm_;
	FinishedDrawings red_;
	FinishedDrawings suspicious_;
	std::wstring faceFile_;
	face::FaceLook look_;
	const face::Manners* manners_ = nullptr;
	double redNeededAt_ = 0;
	double suspiciousNeededAt_ = 0;
};

// How a robot of this kind looks while it waits: the smoke of its cigar starts from there.
face::Pose UsualPose(const face::Manners& manners);

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What a robot notices, as far as its face is concerned: where the player is, whether its body turns, what makes it
// suspicious, what hits it, and that it dies; and what follows from that for its picture and its screen. The robots
// (solo_face.h, robot_group.h) ask, and pass it on to whatever draws the face. The game is only read here.
#pragma once

#include "../engine/actors.h"
#include "../engine/player_view.h"
#include "../faces/acting/gaze.h"
#include "../glass/cracks.h"
#include "robot_gaze.h"
#include "robot_limits.h"

#include <cstdint>

// How a picture slips.
struct PictureSlip
{
	double strength = 0;  // up to 1; 0: it doesn't
	double seconds = 0;
};

// The same, as strong and as long as the settings say.
PictureSlip AsSettingsSay(const PictureSlip& slip);

// How the picture of a robot slips when it has got another face (face_changes.h).
constexpr PictureSlip kSlipAfterFaceChange = {0.9, 0.6};

// Whoever notices something: a robot, or one of the big screens on a wall.
struct SensingRobot
{
	uint32_t id;
	void* ref;               // the reference that had this id when it was found
	const char* kind;        // for the log
	bool isRed;              // its screen is, because of a fight
	bool isBigScreen = false;
};

class RobotSenses
{
public:
	// What has happened since the last look.
	struct News
	{
		int hitWay = 0;          // -1 or 1: something has hit it, and its head jerks to that side
		bool isHardHit = false;  // one hit that took a lot of its life
		PictureSlip slip;        // as the settings say
	};

	// Every face::kStepSeconds, as long as that robot is there. For another robot than last time it begins anew.
	News Look(const SensingRobot& robot, double now);

	// Whether something has hit this robot since the last look, or it has died. Cheap enough for every frame.
	bool WasStruck(uint32_t id, void* ref) const;

	// Whether its screen is on. One that dies flinches and shuts its eyes first. If it has something to say, that comes
	// before it shuts them. talks: it still does. Every face::kStepSeconds, after Look.
	bool IsScreenOn(bool talks, double now);

	// Whether it is this robot that was looked at last.
	bool Knows(uint32_t id) const { return id_ == id; }

	// ---- as of the last look

	const face::Gaze& Gaze() const { return gaze_; }

	// Something has alerted it, and it isn't in a fight yet.
	bool IsSuspicious() const { return isSuspicious_; }

	// Dead, or switched off.
	bool IsDown() const { return isDown_; }

	// How broken the glass of its screen is.
	const crt_glass::CrackLook& Cracks() const { return cracks_; }

private:
	// What is read from the game.
	struct Sight
	{
		engine::PlayerView view;
		engine::ActorState state;
		bool isAlerted;
		double health;  // 0 to 1
		double screen;  // so much of its screen is left, 0 to 1
	};

	static bool See(void* ref, Sight& sight);
	void MeetNew(uint32_t id, double health, double now);
	void Die(const SensingRobot& robot, const Sight& sight, double now, News& news);
	void FeelHits(const SensingRobot& robot, const Sight& sight, double lost, double passed, double now, News& news);
	void SufferDamage(const SensingRobot& robot, const Sight& sight, double now, News& news);
	void BreakGlass(const SensingRobot& robot, const Sight& sight, bool isNew, const News& news);
	static void TakeRandomGlitch(uint32_t id, double now, News& news);

	uint32_t id_ = 0;
	double lookedAt_ = 0;

	RobotGaze eyes_;
	face::Gaze gaze_;
	bool isSuspicious_ = false;

	double health_ = 1;
	double lostLately_ = 0;             // of its life, within a moment
	double hardHitAt_ = kLongAgo;
	double failsAt_ = 0;                // when the picture of a badly damaged one slips next

	crt_glass::CrackLook cracks_;

	bool isDown_ = false;
	double diedAt_ = kLongAgo;
	double talkedAt_ = kLongAgo;        // after its death
};

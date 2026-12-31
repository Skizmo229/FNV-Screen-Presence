// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// A face of which there is only one near the player at a time: Victor's, Jane's, Marilyn's, Yes Man's, and Yes Man's
// on the big screens of the Lucky 38. It is always drawn live, and takes the place of the game's own texture: whoever shows that
// picture shows this face. Faces that many robots wear at once are in robot_group.h.
#pragma once

#include "../engine/game_data.h"
#include "../engine/references.h"
#include "../engine/voices.h"
#include "../settings/config.h"
#include "live_face.h"
#include "red_alert.h"
#include "robot_senses.h"
#include "wrong_faces.h"

#include <cstdint>

// Whose face it is.
struct SoloFaceInfo
{
	const char* name;                  // for the log
	const char* picture;               // the file of the picture in the game that it replaces
	const wchar_t* faceFile;           // beside the plugin
	const wchar_t* brightnessSetting;
	const ColourChoice* colour;       // the setting
	const char* voiceFolder;           // others may use it too: only the lines in the face file count
	engine::IdList ids;                // the references that have this face
	const bool* isOn;                  // the setting
	bool isBigScreen = false;          // on a wall, and not on a robot
	bool isAlsoAtDam = false;          // also on the screens in the power plant of Hoover Dam
	bool isKept = false;               // also where another mod has put Victor on the screen (wrong_faces.h)
};

class SoloFace
{
public:
	// info has to live as long as this.
	explicit SoloFace(const SoloFaceInfo& info);

	// Every frame.
	void Frame();

	// This setting has been changed in the menu: if this face looks different now, it is drawn anew.
	void Changed(const wchar_t* setting);

	// Gives the game its own picture back, and frees the memory. why: for the log.
	void Leave(const char* why);

private:
	engine::Nearest FindNearest(double now);
	void Arrive(float distance, double now);
	bool IsReady();
	void Act(uint32_t id, bool isNear, double now);
	void TurnRed(double now);
	bool IsSenseDue(uint32_t id, double now) const;
	void Sense(uint32_t id, double now);
	void SeeGlass(uint32_t id, double now);
	void ShowPicture(double now);

	const SoloFaceInfo& info_;
	LiveFace face_;
	face::FaceLook look_;        // that it is drawn with
	engine::VoiceReader voiceReader_;
	RobotSenses senses_;
	RedAlert alert_;
	WrongFaces wrongFaces_;

	engine::Nearest damScreen_;  // the nearest of those at the dam
	double damLookAt_ = 0;
	double lookAt_ = 0;          // when to see whether the game has loaded its picture
	double nearAt_ = 0;          // when the player was near last
	double senseAt_ = 0;
	double applyAt_ = 0;
	bool hasFailed_ = false;     // the face can't be used: the game's own picture stays
	bool isNew_ = false;         // it has only just come into sight: what it does already isn't news
};

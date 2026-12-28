// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// A face that many robots wear at once, such as the policemen on the Strip. The game shows them all the same texture,
// so here each robot gets one of its own: a copy of the game's texture object (texture_copies.h), put into the shader
// of its screen as the game's script command SetSecuritronExpression does it.
//
// Drawing them all live would be too much. The robots that talk and the one nearest to the player are drawn live
// (live_places.h). All others share a few finished drawings (group_drawings.h), among which each robot chooses in its
// own time (simple_acting.h): they blink, look at the player or around, turn red or suspicious, glitch and go off.
// Those near the player that smoke get a texture of their own for that (group_smoke.h).
//
// RobotGroup joins these parts: it knows which robots are here (robot_finder.h), tells each part what happens to them,
// and decides in every frame what each of them shows. Everything here is for the game's thread.
#pragma once

#include "../engine/voices.h"
#include "../faces/manners.h"
#include "../settings/config.h"
#include "faceless_pictures.h"
#include "group_drawings.h"
#include "group_smoke.h"
#include "grouped_robot.h"
#include "live_places.h"
#include "robot_finder.h"
#include "speakers.h"
#include "texture_copies.h"

// Which robots belong to a group, and what they are like.
struct RobotGroupInfo
{
	const char* name;                 // for the log
	GroupPictures pictures;
	const wchar_t* faceFile;          // beside the plugin
	const wchar_t* brightnessSetting;
	const ColourChoice* colour;       // the setting
	const char* voiceFolder;          // others may use it too: only the lines in the face file count
	const bool* isOn;                 // the setting
	const face::Manners* manners;
	bool hasSiren = false;            // it chirps when something alerts them or a fight begins
	bool smokes = false;              // a cigar, or a hot mug
};

class RobotGroup
{
public:
	// info has to live as long as the group.
	explicit RobotGroup(const RobotGroupInfo& info) : info_(info), voiceReader_(info.voiceFolder) {}

	// Every frame.
	void Frame();

	// This setting has been changed in the menu: if the finished drawings look different now, they are made anew.
	void Changed(const wchar_t* setting);

	// Gives all of them the game's own picture back, and frees the memory. why: for the log.
	void Leave(const char* why);

private:
	FacelessPictures& Faceless() const { return FacelessPicturesFor(*info_.colour); }
	// ---- who is here
	void LookAround(double now);
	GroupedRobot& Meet(const FoundRobot& found, double now);
	void NoticeState(GroupedRobot& robot, const FoundRobot& found, double now);
	void ForgetGone();
	void Forget(GroupedRobot& robot);

	// ---- its own texture
	void KeepPicture(GroupedRobot& robot, void* screen, double now);
	void GiveCopy(GroupedRobot& robot, void* screen);
	static void LoseCopy(GroupedRobot& robot);

	// ---- what they do
	bool IsReady();
	void Wake();
	void Animate(double now);
	void GivePlacesToSpeakers(engine::Voice* voices, int count, double now);
	void Step(GroupedRobot& robot, double now);
	void Feel(GroupedRobot& robot, LivePlace* place, double now);
	void SwitchScreen(GroupedRobot& robot, LivePlace* place, double now);
	void SlipPicture(GroupedRobot& robot, const PictureSlip& slip, double now);
	void DrawLive(LivePlace& place, const face::VoicesNow& voices, double now);

	// ---- what they show
	void Show(double now);
	IDirect3DTexture9* PictureOf(GroupedRobot& robot, double now);

	const RobotGroupInfo& info_;
	engine::VoiceReader voiceReader_;
	Speakers speakers_;
	GroupedRobots robots_;
	TextureCopies copies_;
	LivePlaces places_;
	GroupDrawings drawings_;
	GroupSmoke smoke_;

	bool isAwake_ = false;     // the drawings are made, or there already
	face::FaceLook look_;      // that they are made with
	bool hasFailed_ = false;   // the face can't be used: the game's own picture stays
	double lookAt_ = 0;
	double nearestAt_ = 0;     // when to see who is nearest
	double seenAt_ = kLongAgo;  // when a robot was here last
	double lastBeat_ = 0;      // see ColourTurn::Follow
};

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The scene for everything that happens to robots of which there are many: nine of one kind stand in a row to the east
// of each other, and at the end of it one of another kind. The player walks around them. The scene lets time pass, and
// says what is seen on their screens.
#pragma once

#include "face_artist.h"
#include "made_up_game/game.h"
#include "made_up_game/graphics.h"
#include "made_up_game/made_up_time.h"
#include "made_up_game/robot.h"
#include "mouth_reader.h"
#include "robot_kinds.h"
#include "shared/film.h"
#include "shared/picture.h"

#include <array>
#include <deque>
#include <string>

class GroupScene
{
public:
	static constexpr int kRobots = 9;
	static constexpr int kStranger = kRobots;  // the one of the other kind
	static constexpr int kFilmed = 6;          // of so many the mouths are read, and the film shows them

	// The settings are read, and only this kind is switched on; no glitches come by themselves.
	GroupScene(const RobotKind& kind, const Voices& voices);

	const RobotKind& kind;
	const Voices voices;

	made_up_game::Game game;
	made_up_game::Graphics graphics;
	made_up_game::GameTexture picture;        // on the screens of the nine
	made_up_game::GameTexture otherPicture;   // on that of the stranger
	std::deque<made_up_game::Robot> robots;
	made_up_game::Frames frames;

	// ---- the player

	// Stands so far away from robot 0, so many degrees to that robot's right.
	void StandInFrontOfFirst(double degreesToItsRight, float distance);
	void StandAmongThem() { game.player.MoveTo(0); }
	void WalkFarAway() { game.player.MoveTo(-9000); }

	// ---- time passes; after it, mostOpen and changes say what has happened meanwhile

	void Run(double seconds);
	void RunUnseen(double seconds) { frames.RunUnseen(seconds); }

	// How far each mouth was open at most.
	std::array<double, kFilmed> mostOpen = {};

	// How often each robot has shown another picture since ForgetChanges, and how many of them at once.
	std::array<int, kRobots> changes = {};
	int mostChangesAtOnce = 0;
	void ForgetChanges();

	// ---- what is seen

	// Looks at a robot's screen; `seen` is its picture then. False if it shows a picture of the game's, which isn't
	// looked at: `seen` stays as it was.
	bool LookAt(int robot);
	Picture seen{kSeenSize, kSeenSize};

	// 1 is grey, more than 2 is red; 0 if it can't be looked at.
	double RednessOf(int robot);

	// How bright a screen is; -1 if it can't be looked at.
	double BrightnessOf(int robot);

	// The robots wait with this picture: from now on mouths are compared with it.
	void RememberWaiting(int robot, bool red = false);

	// ---- which texture that is

	const made_up_game::NiObject* TextureOf(int robot) const { return robots[robot].shader.Texture(); }
	IDirect3DTexture9* Shown(int robot) const { return robots[robot].shader.Shown(); }

	// The texture object is the game's; or at least the picture in it.
	bool HasGameTexture(int robot) const { return TextureOf(robot) == &picture; }
	bool ShowsGamePicture(int robot) const { return HasGameTexture(robot) || Shown(robot) == picture.Original(); }
	bool AllShowGamePicture() const;
	bool StrangerHasGameTexture() const { return TextureOf(kStranger) == &otherPicture; }
	bool StrangerShowsGamePicture() const { return Shown(kStranger) == otherPicture.Original(); }

	// The plugin's own textures can be told by their size: a robot that is drawn live has the largest; the finished
	// drawings that the others share are half as large; what is only seen for a moment is a quarter of it.
	bool IsDrawnLive(int robot) const;
	bool HasFinishedDrawing(int robot) const;
	bool HasMomentaryDrawing(int robot) const;

	// ---- voices

	// This robot says a line; kNobody: the voice has no 3D object.
	static constexpr int kNobody = -1;
	made_up_game::PlayingSound* Say(const std::string& line, int robot,
	                                made_up_game::VoiceState state = made_up_game::VoiceState::kHeard);
	void EndVoice(made_up_game::PlayingSound*& voice) { game.audio.End(voice); }

	// ---- what the game does to them

	void SetFighting(std::initializer_list<int> which, bool fights);
	void SetAlerted(std::initializer_list<int> which, bool isAlerted);

	// A script gives a robot the face of the other kind, or its own again.
	void GiveOtherFace(int robot) { robots[robot].shader.SetTexture(otherPicture); }
	void GiveOwnFace(int robot) { robots[robot].shader.SetTexture(picture); }

private:
	void SetUpRobots();
	void LookAtAll();
	void CountChanges();
	void ReadMouths();
	uint64_t MarkOf(int robot) const;

	MouthReader mouth_;
	std::array<uint64_t, kRobots> marks_ = {};
	int frameCount_ = 0;
	Film film_;
	Picture filmed_{768, 512};
};

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The scene for a face that belongs to one robot only: Victor, Jane, Marilyn, Yes Man, or Yes Man on the big screen in the
// penthouse. The robot stands somewhere, and the player comes near it and goes away again. The scene lets time pass,
// and says what is seen on the robot's screen.
//
// The robot has no model that could be looked into, as if something were wrong with it. So the plugin knows nothing of
// its body: where it looks, what hits it and how its screen goes off is tested with the police (life_test.cpp).
#pragma once

#include "face_artist.h"
#include "made_up_game/game.h"
#include "made_up_game/graphics.h"
#include "made_up_game/made_up_time.h"
#include "mouth_reader.h"
#include "robot_kinds.h"
#include "shared/film.h"
#include "shared/picture.h"

#include <optional>
#include <string>
#include <vector>

// Whose face it is, and what a test has to know of it.
struct SoloRobot
{
	const char* name;                    // on the command line
	const char* voiceFolder;
	const char* picture;                 // on its screen in the game
	const char* besidePicture;           // of another one that stands beside it
	uint32_t id;                         // of the reference in the game
	int levels;                          // so many smaller copies its picture has, with itself
	RECT mouth;                          // on a picture of kSeenSize
	const wchar_t* faceFile = nullptr;   // of a robot that waits with other mouths than a shut one
	int bigScreenLeft = 0;               // it is a big screen: its picture is wider, and is looked at from here on
	uint32_t besideId = 0;               // the one beside it has a face of its own as well
	ColourChoice Config::*colour = nullptr;  // the setting of the colour of its screen

	bool IsBigScreen() const { return bigScreenLeft > 0; }
};

// Null if there is none with this name.
const SoloRobot* FindSoloRobot(const std::string& name);

class SoloFaceScene
{
public:
	SoloFaceScene(const SoloRobot& who, const Voices& voices);

	const SoloRobot& who;
	const Voices voices;

	made_up_game::Game game;
	made_up_game::Graphics graphics;
	made_up_game::GameTexture picture;  // the robot's, in the game
	made_up_game::GameTexture beside;
	made_up_game::Actor robot;
	made_up_game::Frames frames;

	// ---- the player

	void ComeNear() { game.player.MoveTo(kRobotEast + 150); }
	void WalkAway() { game.player.MoveTo(kRobotEast + 9000); }

	// ---- time passes; after it, mostOpen says how far the mouth was open at most

	void Run(double seconds);
	double mostOpen = 0;

	// When the mouth was first open since ForgetOpening; negative while it wasn't.
	double firstOpenAt = -1;
	void ForgetOpening() { firstOpenAt = -1; }

	// How far the mouth was open in every frame since this was cleared.
	std::vector<double> openings;

	// ---- what is seen

	Picture seen{kSeenSize, kSeenSize};
	double RednessNow() const { return Redness(seen); }

	// From now on the mouth is compared with what is seen now, and with the other mouths with which this robot waits.
	void RememberWaiting();
	// Only with what is seen now.
	void RememberOnlyThis() { mouth_.SetWaitingPictures({seen}); }

	// ---- voices

	made_up_game::PlayingSound* Say(const std::string& line,
	                                made_up_game::VoiceState state = made_up_game::VoiceState::kHeard);
	void EndVoice(made_up_game::PlayingSound*& voice) { game.audio.End(voice); }

	// Completes the film.
	void EndFilm() { film_.Close(); }

private:
	static constexpr float kRobotEast = -72314;  // far from the middle of the world, as in the game

	void LookAtScreen();
	Picture DrawWaiting(FaceArtist& artist, const face::Expression& expression) const;

	made_up_game::GameObject unknownModel_;
	std::optional<made_up_game::Actor> besideRobot_;
	MouthReader mouth_;
	Film film_;
};

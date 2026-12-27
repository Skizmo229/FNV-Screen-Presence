// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Five robots whose animations roll their pictures, dim their glass and crackle, as the game's idle movement does
// (idle_movement.h). The scene does in every frame what the game does, and looks where the picture really is and how
// much the glass really shines: that is what is drawn. There are no textures here, and no drawings.
//
// Only the parts of the plugin that care for glitches run, 60 times a second. So half an hour passes in a few seconds.
#pragma once

#include "made_up_game/game.h"
#include "made_up_game/robot.h"

#include <array>
#include <deque>
#include <vector>

class GlitchScene
{
public:
	static constexpr int kRobots = 5;
	// The last two have the same texturing property, as robots of a kind may. What is seen of it is counted for the
	// first of them, so only the others are watched.
	static constexpr int kWatched = kRobots - 1;
	static constexpr int kDrawnFaces = 3;  // the plugin draws the faces of the first ones, so their pictures can slip

	enum Kind
	{
		kSlip,
		kRoll,
		kLightDrop,
		kKinds
	};

	// Something that is seen on a screen.
	struct Event
	{
		int robot;
		Kind kind;
		double at;
	};

	GlitchScene();

	made_up_game::Game game;
	std::deque<made_up_game::Robot> robots;

	// ---- time passes

	void Run(double seconds);

	// Lets all animations stand still for so long.
	void RunStanding(double seconds);

	// Everything has come to rest, and nothing has been counted yet.
	void StartAnew();

	// ---- how the scene is played

	bool facesAreDrawn = true;

	// Whoever draws the face of this robot live behind the curved glass asks how it rolls there; kNobody: nobody does.
	static constexpr int kNobody = -1;
	int drawnLive = kNobody;

	// All robots play this idle movement (a form); null: the usual one.
	void SetIdle(made_up_game::GameObject* idle);

	// All of them began their movement at the same moment, or each at another.
	void MoveInStep(bool inStep);

	// ---- what was seen and heard since StartAnew

	std::vector<Event> events;
	std::vector<Event> EventsOf(int robot) const;
	int Count(Kind kind) const;

	int gameCracklesHeard = 0;
	int gameCracklesStopped = 0;
	int OurCrackles() const { return static_cast<int>(game.audio.requested.size()); }

	int RollsOfGame(int robot) const { return watch_[robot].rollsOfGame; }  // how often its animation rolled it
	int RollsSeen(int robot) const { return watch_[robot].rollsSeen; }

	// The robot that is drawn live: how often its picture has rolled behind the glass, and how far that squeezed or
	// stretched it at most.
	int rollsInDrawing = 0;
	float farthestInDrawing = 0;

	// Says all of it in one line.
	void TellAll(const char* what) const;

	// A crackle begins on this robot that ends after 0.4 s. Returns its number.
	uint32_t StartCrackle(int robot);

private:
	struct Crackle
	{
		made_up_game::PlayingSound* sound;
		double at;
		bool isStopped = false;
	};

	// What is seen of a robot. A roll goes on until the picture has been at rest for some time.
	struct Watch
	{
		double phase = 0;              // how much further it is in its movement than the others
		int rollsOfGame = 0;
		int rollsSeen = 0;
		bool isRolledByGame = false;
		bool isSeenRolling = false;
		double lastRolledByGame = 0;
		double lastSeenRolling = 0;
		double lastDark = 0;
	};

	void DoFrame();
	void LookAtDrawing(double now);
	void AskForSlips(double now);
	void CareForCrackles(double now);
	void Animate(int robot, double now);
	void LookAt(int robot, bool isRolledByGame, double now);

	std::array<Watch, kRobots> watch_;
	std::vector<Crackle> crackles_;
	bool standsStill_ = false;
	double lastRollInDrawing_ = 0;
};

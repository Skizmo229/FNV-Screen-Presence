// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The scene with many robots (group_scene.h), for tests that look at more than their mouths: which eyes they have,
// whether something hurts them, whether their picture is out of shape. Robot 0 is the nearest and so drawn live; robot
// 3 stands for those that share finished drawings.
#pragma once

#include "eye_reader.h"
#include "face_artist.h"
#include "group_scene.h"

#include <array>
#include <functional>

class LifeScene : public GroupScene
{
public:
	static constexpr int kLive = 0;
	static constexpr int kShared = 3;

	// The robots have no passing moods here: those would only confuse what is read from their faces.
	LifeScene(const RobotKind& kind, const Voices& voices);

	// ---- eyes

	// Which eyes a robot has now; -1 if it can't be looked at.
	int EyesOf(int robot);

	// How much its picture differs from the best drawing that was found for it.
	double Unlikeness() const { return eyes_.Unlikeness(); }

	// The heads may have moved so many points further than usual.
	void SearchFurther(int points) { eyes_.SearchFurther(points); }

	// Lets time pass, and looks at the eyes ten times a second.
	EyesSeen WatchEyes(double seconds, int robot);

	// ---- pictures out of shape

	// Lets time pass, and says in how many pictures, one every 0.08 s, the robot looks quite different from now. It
	// waits for a moment in which the robot neither blinks nor slips before that. begin: what happens then.
	int CountSlips(double seconds, int robot, const std::function<void()>& begin = {});

	// Whether that robot shows one of the finished drawings of a hard hit in a fight.
	bool ShowsHardHit(int robot) const;

	// ---- what happens to them

	float& HealthOf(int robot) { return robots[robot].actor.health; }
	void SetLifeState(int robot, made_up_game::LifeState state) { robots[robot].actor.SetLifeState(state); }

	int CountCrackles() const { return game.audio.CountCrackles(); }

private:
	void DrawHardHits();

	FaceArtist artist_;
	EyeReader eyes_;
	std::array<Picture, 3> hardHits_;
};

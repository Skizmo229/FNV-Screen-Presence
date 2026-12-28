// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// One picture that the game's animations roll, taken out of their hands together with the light of its glass: what is
// seen of what they want, and what is shown instead. PictureRolls has one for every picture that is here.
//
// There are two kinds, with rules of their own: on a robot's glass the game's rolls and flicker are only seen where
// they belong to a movement, and the random glitches come in their place. On a big screen the game's rolls are seen,
// but not more often than the setting BigScreenRollEvery says. All times are in seconds.
#pragma once

#include "../engine/controller_stand_in.h"
#include "../engine/picture_place.h"
#include "../glass/picture_view.h"
#include "glitch_playback.h"
#include "picture_finder.h"

#include <cstdint>
#include <vector>

// How often the game has rolled a picture on a big screen since it was started, for the log.
struct BigScreenRollCounts
{
	int shown = 0;
	int heldBack = 0;
};

class RollingPicture
{
public:
	// Takes a picture that was found. False if the game has never moved it yet; then it can be tried again later. It is
	// on no robot before AddOwner is called.
	bool Take(const FoundPicture& found, double now);

	// The game has everything back, and the picture is where its animations want it.
	void GiveBack();

	// The robots or the big screen that it is on. Usually it is one, but robots of the same kind can share a picture.
	void ClearOwners() { owners_.clear(); }
	void AddOwner(uint32_t id) { owners_.push_back(id); }
	bool HasOwners() const { return !owners_.empty(); }
	bool IsOn(uint32_t id) const;
	uint32_t FirstOwner() const { return owners_.empty() ? 0 : owners_[0]; }

	bool IsOnBigScreen() const { return isOnBigScreen_; }
	bool IsFace() const { return isFace_; }  // see FoundPicture

	// The objects of the game that are taken; null if they aren't.
	void* Texturing() const { return place_.Property(); }
	void* Material() const { return light_.Real(); }

	// Takes the light of the glass as well, by its material, unless somebody else has it (ReleaseLight).
	void TakeLight(void* material);
	bool HasLight() const { return light_.IsTaken(); }

	// Takes what the game has added to that light since. To be called now and then.
	void TakeNewLightControllers() { light_.TakeNewControllers(); }

	// The light belongs to somebody else from now on, and stays as it is now.
	void ReleaseLight();

	// That is over: the light may be taken again.
	void AllowLight() { lightIsReleased_ = false; }

	// Once per frame, for a picture on a robot: the random glitches, or what the game does if that is to be seen.
	void PlayGlitches(double now);

	// Once per frame, for a picture on a big screen: the game's own rolls, as often as they are wanted.
	void FollowGame(double now, BigScreenRollCounts& counts);

	// Plans when the game's next roll on a big screen may be seen.
	void PlanGameRoll(double now);

	// Whether what the game does to a robot's picture now is to be seen.
	bool ShowsGame(double now);

	// The picture is drawn live, and rolls in its drawing: how it does so now goes into the view. For a moment after
	// this, it stays still on the glass.
	void RollInDrawing(double now, crt_glass::View& view);

private:
	static constexpr double kNever = -1;

	void StartGlitches(double now);
	void BeginGameRoll(double now, BigScreenRollCounts& counts);
	void EndGameRoll(double now);
	void Show(const engine::Placement& placement, double now);

	engine::PicturePlace place_;
	engine::LightStandIn light_;
	std::vector<uint32_t> owners_;
	bool isOnBigScreen_ = false;
	bool isFace_ = true;
	bool lightIsReleased_ = false;
	engine::Placement shown_;      // how it rolls now, on the glass or in its drawing
	double drawnUntil_ = kNever;  // so long it rolls in its drawing

	// On a robot.
	GlitchPlayback glitches_;
	double gameSeenUntil_ = kNever;  // so long what the game does is to be seen

	// On a big screen.
	int framesRolled_ = 0;  // in a row, counted up to where it is a roll for certain
	bool gameRolls_ = false;
	bool gameRollIsShown_ = false;
	double lastRolledAt_ = 0;
	double nextGameRollAt_ = 0;  // before that, none is shown
};

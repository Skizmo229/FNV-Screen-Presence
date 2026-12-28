// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See live_places.h.
#include "live_places.h"

#include "../settings/config.h"

#include <algorithm>

namespace
{
	constexpr float kNearestReach = 1500;    // further away the finished drawings are good enough
	constexpr float kHardlyFarther = 1.2f;   // a silent robot keeps its place as long as no other is this much nearer
	constexpr double kLeastSeconds = 2;      // so long a place isn't given to another robot because of the distance
	constexpr double kUnusedSeconds = 20;
	constexpr double kVoiceComesSeconds = 0.3;  // the listener needs a frame to find the voice that was given to it
	constexpr double kSlipGoesOn = 0.8;      // so strong a slipping picture still slips when it is drawn live
}

void LivePlaces::Open(const std::wstring& faceFile, const face::FaceLook& look, const char* kind,
                      const face::Manners& manners)
{
	faceFile_ = faceFile;
	look_ = look;
	kind_ = kind;
	manners_ = &manners;
	OpenPlace(places_[0]);
}

void LivePlaces::OpenPlace(LivePlace& place)
{
	place.face.Open(faceFile_, look_);
	place.face.Screen().SetName(kind_);
}

void LivePlaces::Close()
{
	for (LivePlace& place : places_)
	{
		place.face.Close();
		place.face.Screen().ResetCounters();
		place.robot = 0;
	}
}

LivePlace* LivePlaces::Of(uint32_t robot)
{
	for (LivePlace& place : places_)
		if (place.robot == robot)
			return &place;
	return nullptr;
}

LivePlace* LivePlaces::FindFree()
{
	return Of(0);
}

// The last places first: the first one is best for the nearest robot, because it is always loaded.
LivePlace* LivePlaces::FindForSpeaker(uint32_t robot, double now)
{
	if (LivePlace* own = Of(robot))
		return own;
	for (int i = kPlaces - 1; i >= 0; --i)
		if (!places_[i].robot)
			return &places_[i];
	for (int i = kPlaces - 1; i >= 0; --i)
		if (!places_[i].IsBusy(now))
			return &places_[i];
	return nullptr;
}

LivePlace* LivePlaces::GiveToSpeaker(const GroupedRobot& robot, double now)
{
	LivePlace* place = FindForSpeaker(robot.id, now);
	if (!place)
		return nullptr;
	if (place->robot != robot.id)
		Give(*place, robot, now);
	place->keptUntil = now + kVoiceComesSeconds;
	return place;
}

// The place that the nearest robot has already, or that of one which is hardly farther away: no to and fro. Takes back
// those whose robots are gone.
LivePlace* LivePlaces::FindForNearest(GroupedRobots& robots, const GroupedRobot* nearest, double now)
{
	LivePlace* kept = nullptr;
	for (LivePlace& place : places_)
	{
		const GroupedRobot* owner = place.robot ? RobotWith(robots, place.robot) : nullptr;
		if (!owner)
			place.robot = 0;
		else if (nearest && owner == nearest)
			kept = &place;
		else if (nearest && !kept && !place.IsBusy(now) && owner->distance < nearest->distance * kHardlyFarther)
			kept = &place;
	}
	return kept;
}

void LivePlaces::KeepNearest(GroupedRobots& robots, double now)
{
	const GroupedRobot* nearest = NearestAwake(robots);
	if (nearest && nearest->distance > kNearestReach)
		nearest = nullptr;
	const LivePlace* kept = FindForNearest(robots, nearest, now);
	for (LivePlace& place : places_)
		if (place.robot && &place != kept && !place.IsBusy(now) && now - place.usedAt > kLeastSeconds)
			place.robot = 0;
	if (!nearest || kept)
		return;
	if (LivePlace* free = FindFree())
		Give(*free, *nearest, now);
}

// This robot is drawn live from now on, and goes on with what it does.
void LivePlaces::Give(LivePlace& place, const GroupedRobot& robot, double now)
{
	OpenPlace(place);
	place.robot = robot.id;
	place.isDrawn = false;
	place.isSmokeAligned = false;
	place.usedAt = now;
	place.face.BeginAnew();
	face::FaceActing& acting = place.face.Acting();
	acting.UseManners(*manners_);
	acting.Alert(robot.colour.IsRed(), true);
	acting.situation = {robot.senses.Gaze(), robot.senses.IsSuspicious(), robot.isDown};
	const double slipSeconds = robot.acting.SlipSecondsLeft(now);
	if (slipSeconds > 0)
		acting.Slip(kSlipGoesOn * g_config.glitchStrength / 100, slipSeconds);
}

void LivePlaces::TakeFrom(uint32_t robot)
{
	if (LivePlace* place = Of(robot))
		place->robot = 0;
}

void LivePlaces::CloseUnused(double now)
{
	for (LivePlace& place : places_)
	{
		const bool isFirst = &place == &places_[0];
		if (!isFirst && place.face.IsOpen() && !place.robot && now - place.usedAt > kUnusedSeconds)
			place.face.Close();
	}
}

int LivePlaces::DrawingsShown() const
{
	int count = 0;
	for (const LivePlace& place : places_)
		count += place.face.Screen().Uploads();
	return count;
}

double LivePlaces::MsPerDrawing() const
{
	double longest = 0;
	for (const LivePlace& place : places_)
		longest = (std::max)(longest, place.face.MsPerDrawing());
	return longest;
}

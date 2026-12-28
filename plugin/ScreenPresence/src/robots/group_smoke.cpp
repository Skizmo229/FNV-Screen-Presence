// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See group_smoke.h.
#include "group_smoke.h"

#include "group_drawings.h"

#include <algorithm>
#include <cmath>

namespace
{
	constexpr size_t kMostScreens = 12;
	constexpr float kNear = 2500;         // smoke further away doesn't have to move
	constexpr float kStaysNear = 1.15f;   // so much further it keeps its texture: no to and fro
	constexpr float kMuchNearer = 1.3f;   // and so much nearer another robot has to be to get it instead

	constexpr double kLoopSeconds = face::kSmokeLoopSteps * face::kStepSeconds;
	constexpr double kGoldenPart = 0.618;  // of the loop, from one robot to the next: that spreads any number evenly

	RECT Around(const RECT& a, const RECT& b)
	{
		return {(std::min)(a.left, b.left), (std::min)(a.top, b.top), (std::max)(a.right, b.right),
		        (std::max)(a.bottom, b.bottom)};
	}

	// Which step of the loop is seen at that time, 0 or more.
	int StepAt(double seconds)
	{
		const long long step = static_cast<long long>(floor(seconds / face::kStepSeconds)) % face::kSmokeLoopSteps;
		return static_cast<int>(step + face::kSmokeLoopSteps);
	}
}

IDirect3DTexture9* SmokeScreen::Show(const std::vector<uint8_t>& drawing, SmokeLoop& loop, const PlacedSmoke& smoke)
{
	if (!texture_.EnsureSize(SmokeLoop::kSize, SmokeLoop::kSize, face::kPictureLevels - 1))
		return nullptr;
	const bool isNewDrawing = drawing_ != drawing.data();
	if (!isNewDrawing && smoke.IsSamePlace(smoke_))
		return texture_.Texture();
	const RECT area = loop.AreaOf(smoke);
	if (isNewDrawing)
		texture_.Upload(drawing);
	// else the drawing has to be seen again where the last smoke was
	loop.LayOver(drawing, smoke, isNewDrawing ? area : Around(area, smokeArea_), texture_.Texture());
	drawing_ = drawing.data();
	smoke_ = smoke;
	smokeArea_ = area;
	return texture_.Texture();
}

void SmokeScreen::Free()
{
	texture_.Free();
	drawing_ = nullptr;
}

void GroupSmoke::Start(const std::wstring& faceFile, const face::FaceLook& look, const face::Pose& usual)
{
	loop_.Start(faceFile, look, usual);
}

double GroupSmoke::NextAhead()
{
	lastAhead_ = fmod(lastAhead_ + kGoldenPart * kLoopSeconds, kLoopSeconds);
	return lastAhead_;
}

void GroupSmoke::GiveBack(GroupedRobot& robot)
{
	if (robot.smokeScreen)
		robot.smokeScreen->robot = 0;
	robot.smokeScreen = nullptr;
}

void GroupSmoke::Share(GroupedRobots& robots)
{
	if (!IsReady())
		return;
	for (GroupedRobot& robot : robots)
		if (robot.distance > kNear * kStaysNear)
			GiveBack(robot);
	for (;;)
	{
		GroupedRobot* nearest = nullptr;   // of those without
		GroupedRobot* farthest = nullptr;  // of those that have one
		for (GroupedRobot& robot : robots)
		{
			const bool canHave = robot.distance < kNear && robot.offStep == GroupedRobot::kScreenOn;
			if (robot.smokeScreen)
			{
				if (!farthest || robot.distance > farthest->distance)
					farthest = &robot;
			}
			else if (canHave && (!nearest || robot.distance < nearest->distance))
				nearest = &robot;
		}
		SmokeScreen* screen = nearest ? FindScreenFor(*nearest, farthest) : nullptr;
		if (!screen)
			return;
		screen->robot = nearest->id;
		nearest->smokeScreen = screen;
	}
}

// One that nobody has, or a new one, or else that of the farthest robot, if this one is much nearer.
SmokeScreen* GroupSmoke::FindScreenFor(const GroupedRobot& robot, GroupedRobot* farthest)
{
	for (const auto& screen : screens_)
		if (!screen->robot)
			return screen.get();
	if (screens_.size() < kMostScreens)
	{
		screens_.push_back(std::make_unique<SmokeScreen>());
		return screens_.back().get();
	}
	if (!farthest || farthest->distance <= robot.distance * kMuchNearer)
		return nullptr;
	SmokeScreen* screen = farthest->smokeScreen;
	farthest->smokeScreen = nullptr;
	return screen;
}

IDirect3DTexture9* GroupSmoke::Show(const GroupedRobot& robot, const ChosenDrawing& chosen, double now)
{
	SmokeScreen* screen = robot.smokeScreen;
	if (!screen || !IsReady() || (!screen->IsMade() && hasMadeTexture_))
		return nullptr;
	const std::vector<uint8_t>* drawing = chosen.drawings->WithoutSmoke(chosen.number);
	if (!drawing)
		return nullptr;
	if (!screen->IsMade())
		hasMadeTexture_ = true;
	const face::Point smokeFrom = chosen.drawings->SmokeFrom(chosen.number);
	return screen->Show(*drawing, loop_, loop_.Place(smokeFrom, StepAt(now + robot.smokeAhead), chosen.red));
}

void GroupSmoke::ForgetDrawings()
{
	for (const auto& screen : screens_)
		screen->Forget();
}

void GroupSmoke::Free()
{
	loop_.Free();
	for (const auto& screen : screens_)
		screen->Free();
	screens_.clear();
}

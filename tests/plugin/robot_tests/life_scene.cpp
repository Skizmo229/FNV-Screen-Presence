// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See life_scene.h.
#include "life_scene.h"

#include "faces/manners.h"

#include <windows.h>

#include <algorithm>
#include <iterator>

namespace
{
	using namespace made_up_game;

	// Eyes can only be told of these two; the broken ones are looked at in other ways.
	const RobotKind& KindWithEyes(const RobotKind& kind)
	{
		return kind.isBroken ? *FindRobotKind("police") : kind;
	}

	void RemovePassingMoods(const face::Manners& constant)
	{
		face::Manners& manners = const_cast<face::Manners&>(constant);
		DWORD before;
		VirtualProtect(&manners, sizeof(manners), PAGE_READWRITE, &before);
		std::fill(std::begin(manners.passing), std::end(manners.passing), manners.calm);
		std::fill(std::begin(manners.passingInFight), std::end(manners.passingInFight), manners.fighting);
	}
}

LifeScene::LifeScene(const RobotKind& itsKind, const Voices& itsVoices) :
	GroupScene(itsKind, itsVoices), artist_(KindWithEyes(itsKind).faceFile), eyes_(artist_, KindWithEyes(itsKind))
{
	RemovePassingMoods(face::kOfficial);
	RemovePassingMoods(face::kSoldier);
	DrawHardHits();
}

// The same drawings as the plugin makes for its robots: clenched teeth, the eyes shut, the head thrown to a side.
void LifeScene::DrawHardHits()
{
	constexpr uint32_t kFirstSeed = 0x70000000;
	for (int i = 0; i < static_cast<int>(hardHits_.size()); ++i)
	{
		face::Pose pose;
		pose.expression = {face::kGrim + face::kMouthTeeth, face::kEyesShut, BrowsInPain()};
		pose.head = i % 2 ? face::Head{-3, -12, 8} : face::Head{4, 16, 8};
		pose.picture.red = true;
		pose.picture.slip = 0.4 + 0.2 * i;
		pose.picture.slipSeed = kFirstSeed + 31 * (i + 3);
		hardHits_[i] = artist_.DrawSmall(pose);
	}
}

int LifeScene::EyesOf(int robot)
{
	return LookAt(robot) ? eyes_.Read(seen) : -1;
}

EyesSeen LifeScene::WatchEyes(double seconds, int robot)
{
	EyesSeen eyes;
	for (double passed = 0; passed < seconds; passed += 0.1)
	{
		Run(0.1);
		eyes.Count(EyesOf(robot));
	}
	return eyes;
}

int LifeScene::CountSlips(double seconds, int robot, const std::function<void()>& begin)
{
	constexpr double kOutOfShape = 5;
	constexpr double kQuiteDifferent = 3;
	constexpr int kMostTries = 40;
	const auto isUsual = [&] { return !AreShutOrBlink(EyesOf(robot)) && Unlikeness() <= kOutOfShape; };
	// two steps in a row that look alike: slipping pictures never do, but a single one can look nearly usual
	Picture usual;
	for (int i = 0; i < kMostTries; ++i)
	{
		const bool wasUsual = isUsual();
		usual = seen;
		Run(face::kStepSeconds);
		if (wasUsual && isUsual() && Difference(seen, usual, kRed) <= kQuiteDifferent)
			break;
	}
	if (begin)
		begin();
	int slips = 0;
	for (double passed = 0; passed < seconds; passed += face::kStepSeconds)
	{
		Run(face::kStepSeconds);
		LookAt(robot);
		slips += Difference(seen, usual, kRed) > kQuiteDifferent;
	}
	return slips;
}

bool LifeScene::ShowsHardHit(int robot) const
{
	constexpr double kSame = 2;
	Picture shown;
	if (!ReadTexture(Shown(robot), 0, shown))
		return false;
	return std::any_of(hardHits_.begin(), hardHits_.end(), [&](const Picture& hit) {
		return shown.width == hit.width && Difference(shown, hit, kRed) < kSame;
	});
}

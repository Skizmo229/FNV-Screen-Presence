// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See robot_kinds.h.
#include "robot_kinds.h"

namespace
{
	constexpr const char* kPolicePicture = "textures\\creatures\\securitron\\Police_Neutral.dds";
	constexpr const char* kArmyPicture = "textures\\creatures\\securitron\\Infantry_Neutral.dds";

	constexpr RECT kUsualEyes = {168, 200, 346, 278};

	RobotKind Police()
	{
		RobotKind kind = {"police", "RobotVictor", kPolicePicture,
		                  "textures\\creatures\\securitron\\Police_Alert.dds", kArmyPicture,
		                  L"ScreenPresence_Police.dat", &Config::police, &Config::army,
		                  {206, 298, 306, 350}, kGreen, kUsualEyes,
		                  &Config::policeColour};
		kind.hasSiren = true;
		return kind;
	}

	RobotKind Army()
	{
		RobotKind kind = {"army", "RobotVictor", kArmyPicture,
		                  "textures\\creatures\\securitron\\Infantry_Alert.dds", kPolicePicture,
		                  L"ScreenPresence_Army.dat", &Config::army, &Config::police,
		                  {222, 312, 290, 352}, kRed, {160, 208, 355, 285},
		                  &Config::armyColour};
		kind.hasSiren = true;
		kind.smokes = true;
		return kind;
	}

	RobotKind Muggy()
	{
		RobotKind kind = {"muggy", "NVDLC03MuggyVoiceSinkMale",
		                  "textures\\nvdlc03\\creatures\\nvsecuritron\\Muggy_D.dds", nullptr, kPolicePicture,
		                  L"ScreenPresence_Muggy.dat", &Config::muggy, &Config::police,
		                  {228, 306, 312, 376}, kRed, kUsualEyes,
		                  &Config::muggyColour};
		kind.waitsWithOtherMouths = true;
		kind.smokes = true;  // his hot mug
		return kind;
	}

	RobotKind Berserk()
	{
		RobotKind kind = {"berserk", "NVDLC03BerserkSecuritron",
		                  "textures\\nvdlc03\\creatures\\nvsecuritron\\BeserkSecuritron_D.dds",
		                  nullptr, kPolicePicture,
		                  L"ScreenPresence_Berserk.dat", &Config::brokenRobots, &Config::police,
		                  {228, 290, 372, 360}, kGreen, kUsualEyes,
		                  &Config::brokenRobotsColour};
		kind.isBroken = true;
		return kind;
	}

	const RobotKind kKinds[] = {Police(), Army(), Muggy(), Berserk()};
}

const RobotKind* FindRobotKind(const std::string& name)
{
	for (const RobotKind& kind : kKinds)
	{
		if (name == kind.name)
			return &kind;
	}
	return nullptr;
}

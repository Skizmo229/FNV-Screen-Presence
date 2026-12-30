// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What the plugin knows of the game's data files: the ids of references and idles in FalloutNV.esm, names of parts in
// the models of the robots and screens, and what the game's animations write there. The names in the comments are
// editor ids, which the GECK shows.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace engine
{
	// One of the lists below, handed on without copying it.
	template <typename Item>
	struct ListOf
	{
		const Item* first = nullptr;
		size_t count = 0;

		constexpr ListOf() = default;
		template <size_t Count>
		constexpr ListOf(const Item (&list)[Count]) : first(list), count(Count) {}

		constexpr const Item* begin() const { return first; }
		constexpr const Item* end() const { return first + count; }
		bool Has(const Item& item) const { return std::find(begin(), end(), item) != end(); }
	};
	using IdList = ListOf<uint32_t>;
	using NameList = ListOf<const char*>;

	// ------------------------------------------------ screens on walls

	// Mr. House's big screens. For the game each is an actor, with animations and a voice.
	constexpr uint32_t kHouseScreens[] = {
		0x001264C5,  // Lucky38MrHouseREF, the penthouse
		0x00171B46,  // Lucky38BasementMrHouseREF
		0x0014B0EA,  // SVMrHouseRef, the securitron vault
	};
	// The same, once Yes Man is in the mainframe.
	constexpr uint32_t kYesManScreens[] = {
		0x0016A21E,  // YesManMainframeREF, the penthouse
		0x00171B45,  // Lucky38BasementYesManREF
	};
	// All of them: Mr. House's, then Yes Man's.
	constexpr uint32_t kBigScreens[] = {
		kHouseScreens[0], kHouseScreens[1], kHouseScreens[2], kYesManScreens[0], kYesManScreens[1],
	};

	// Hoover Dam's power plant: the three control panels from which Mr. House or Yes Man speaks once the override chip
	// is in, and the screens on the walls, which the game switches on one by one as the player walks past.
	constexpr uint32_t kDamScreens[] = {
		0x00153FCE, 0x001332A6, 0x00153FCD,  // VHDMainControlPanel1REF to 3REF
		0x0015F982, 0x0015F984, 0x0015F985, 0x0015F98E, 0x0015F98F, 0x0015F990, 0x0015F991, 0x0015F992,
		0x0015F993, 0x0015F3FD, 0x0015F3FE, 0x0015F3FF, 0x0015F400, 0x0015F401, 0x0015F403, 0x0015F404,
	};

	// ------------------------------------------------ robots that are one of a kind

	constexpr uint32_t kJanes[] = {
		0x00116A52,  // Lucky38JaneREF, the penthouse
		0x0015E112,  // Lucky38JaneSuiteREF
	};
	// The game never switches them on; other mods do.
	constexpr uint32_t kMarilyns[] = {
		0x00116A51,  // Lucky38MarilynREF, the penthouse
		0x0015E113,  // Lucky38MarilynSuiteREF
	};
	// Every Victor with a face on his screen.
	constexpr uint32_t kVictors[] = {
		0x001073E8,  // GSVictorRef, Goodsprings
		0x00103DFE,  // VictorREF, the one that travels
		0x0013BB18,  // Lucky38VictorEntranceREF
		0x0015725F,  // Lucky38VictorElevatorREF, the casino
		0x00157260,  // Lucky38VictorElevatorBasementREF
		0x00157261,  // Lucky38VictorElevatorSuiteREF
		0x00157262,  // Lucky38VictorElevatorPenthouseREF
		0x0011A06B,  // VMQTopsSecMessengerREF: brings Mr. House's message on the Strip; Victor turns up on its screen
	};
	constexpr uint32_t kYesMen[] = {
		0x001164FA,  // VMQTopsYesManREF, the Tops
		0x001554EA,  // VMQTopsYesManREF2, Hoover Dam
		0x00172FC9,  // VHDYesManPunchOutREF, Hoover Dam
		0x0015E111,  // L38YesManREF, the Lucky 38
	};

	// ------------------------------------------------ idles

	// On the big screens: the one that shows the face without an end, and those for when the face talks.
	constexpr uint32_t kIdle_HouseWaits = 0x00176EE1;       // NVPHMCHouseIdle
	constexpr uint32_t kIdle_HouseTalks = 0x00176EE2;       // NVPHMCHouseDialogue02
	constexpr uint32_t kIdle_HouseTalksToo = 0x00176EE3;    // NVPHMCHouseDialogue01
	constexpr uint32_t kIdle_YesManWaits = 0x0016189D;      // NVPHMCYesManIdle
	constexpr uint32_t kIdle_YesManTalks = 0x0016189C;      // NVPHMCYesManDialogue02
	constexpr uint32_t kIdle_YesManTalksToo = 0x00174988;   // NVPHMCYesManDialogue01

	// The movements of a Securitron to which it belongs that the picture on its screen rolls.
	constexpr uint32_t kIdlesWithRoll[] = {
		0x0010DFF2, 0x0010DFF5,  // NVSHitHead, NVSHitTorso
		0x00111446, 0x00111447,  // screenTransition1 and 2, which no script plays
		0x00111EFC, 0x00111EFD,  // NVopeningSecuritron, NVopeningSecuritronIdle: the intro film
	};
	// Old World Blues' broken robots twitch as if hit on the head: NVSCHeadTwitch. The first two digits of its id are
	// the place of that add-on in the load order.
	constexpr uint32_t kIdleInAddOn_HeadTwitch = 0x015668;

	// ------------------------------------------------ lines and sounds

	constexpr const char* kVoices_House = "\\creatureuniquemrhouse\\";

	// ------------------------------------------------ magic effects

	// What every pulse weapon of the game does to whom it hits: the pulse grenade and mine, the pulse gun, the Tesla
	// cannon, the zap glove, the LAER of Old World Blues. The weapons of other mods use them, too.
	constexpr uint32_t kPulseEffects[] = {
		0x0005B146,  // PulseDisableMagicEffect
		0x00121158,  // DummyNVEMPDamage: it only gives the weapon a line in its description
	};

	// ------------------------------------------------ parts of the models, by the beginning of their names

	constexpr const char* kPart_RobotGlass = "Screen01:0";     // the whole name; the picture on a Securitron's screen
	constexpr const char* kBone_RobotGlass = "Bip01 Screen10";  // the bone on which that hangs
	constexpr const char* kParts_RobotReflection[] = {"Screenreflection"};

	// The three pictures on a big screen lie on top of each other: Mr. House's, Yes Man's and "Connection Lost". The
	// names don't tell which is which: Mr. House's picture is on the part called ConnectionLost.
	constexpr const char* kParts_BigScreenPictures[] = {"##HouseScree:", "##ConnectionLost:", "##YesMan:"};
	constexpr const char* kParts_BigScreenReflections[] = {"House_ScreeReflection", "SmallScreen_Reflection"};
	constexpr const char* kParts_BigScreenLine[] = {"##House_ScreeScanline"};  // the light line that runs down over it
	constexpr const char* kParts_SmallScreens[] = {"##SmallScreen", "##Object01:", "##Screen04:"};  // the cameras

	// The faces on the dam's screens: a part for each, of which at most one is lit.
	constexpr const char* kPart_DamHouse = "scren_house";
	constexpr const char* kPart_DamYesMan = "scren_yes";

	// ------------------------------------------------ what the animations write

	// How much the glass of a Securitron shines in all its animations but the one for its death (red, green and blue).
	constexpr float kRobotGlassLight = 0.037f;
}

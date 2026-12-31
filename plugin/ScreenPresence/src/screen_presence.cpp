// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See screen_presence.h. The objects with threads of their own are never destroyed: nothing may wait for a thread while
// the game exits.
#include "screen_presence.h"

#include "effects/big_screen_light.h"
#include "effects/death_screen.h"
#include "effects/glass_overlays.h"
#include "effects/light_band.h"
#include "effects/picture_rolls.h"
#include "effects/random_glitches.h"
#include "effects/sound_effects.h"
#include "engine/fight_lines.h"
#include "engine/game_data.h"
#include "engine/menus.h"
#include "engine/pulse_hits.h"
#include "robots/cracked_screens.h"
#include "robots/crackle_watcher.h"
#include "robots/face_changes.h"
#include "robots/faceless_pictures.h"
#include "robots/nearest_robot.h"
#include "robots/pulse_scramble.h"
#include "screens/vegas_shaders.h"
#include "settings/config.h"
#include "util/clock.h"
#include "util/log.h"
#include "util/paths.h"

namespace
{
	// what it is called in the log, its picture in the game, its parts, the settings of its brightness and its colour,
	// its voices, its places in the game, and the setting that switches it on
	const SoloFaceInfo kVictor = {
		"victor", "victor_neutral.dds", L"ScreenPresence_Victor.dat", L"VictorBrightness",
		&g_config.victorColour, "\\robotvictor\\", engine::kVictors, &g_config.victor};
	const SoloFaceInfo kJane = {
		"jane", "jane_neutral.dds", L"ScreenPresence_Jane.dat", L"JaneBrightness",
		&g_config.janeColour, "\\femaleadult05\\", engine::kJanes, &g_config.jane, false, false, true};
	// The game has her, but only other mods show her.
	const SoloFaceInfo kMarilyn = {
		"marilyn", "marilyn_neutral.dds", L"ScreenPresence_Marilyn.dat", L"MarilynBrightness",
		&g_config.marilynColour, "\\femaleadult02\\", engine::kMarilyns, &g_config.marilyn, false, false, true};
	const SoloFaceInfo kYesMan = {
		"yes man", "yesman_neutral.dds", L"ScreenPresence_YesMan.dat", L"YesManBrightness",
		&g_config.yesManColour, "\\robotyesman\\", engine::kYesMen, &g_config.yesMan, false, true};
	const SoloFaceInfo kYesManScreen = {
		"yes man's big screen", "nvpenthousemetalconsolescreenyesman.dds", L"ScreenPresence_YesMan.dat",
		L"YesManBrightness", &g_config.yesManColour, "\\robotyesman\\",
		engine::kYesManScreens, &g_config.yesMan, true};

	const RobotGroupInfo kPolice = {
		"police", {"police_neutral.dds", "police_alert.dds"}, L"ScreenPresence_Police.dat", L"PoliceBrightness",
		&g_config.policeColour, "\\robotvictor\\", &g_config.police, &face::kOfficial, true};
	const RobotGroupInfo kArmy = {
		"army", {"infantry_neutral.dds", "infantry_alert.dds"}, L"ScreenPresence_Army.dat", L"ArmyBrightness",
		&g_config.armyColour, "\\robotvictor\\", &g_config.army, &face::kSoldier, true, true};
	// Old World Blues
	const RobotGroupInfo kMuggy = {
		"muggy", {"muggy_d.dds", ""}, L"ScreenPresence_Muggy.dat", L"MuggyBrightness",
		&g_config.muggyColour, "\\nvdlc03muggyvoicesinkmale\\", &g_config.muggy, &face::kNeurotic,
		false, true};
	const RobotGroupInfo kBerserk = {
		"berserk", {"beserksecuritron_d.dds", ""}, L"ScreenPresence_Berserk.dat", L"BrokenRobotsBrightness",
		&g_config.brokenRobotsColour, "\\nvdlc03berserksecuritron\\",
		&g_config.brokenRobots, &face::kBroken};
	const RobotGroupInfo kNoSignal = {
		"no signal", {"nullsecuritron_d.dds", ""}, L"ScreenPresence_Null.dat", L"BrokenRobotsBrightness",
		&g_config.brokenRobotsColour, "\\nvdlc03damagedsecuritron\\",
		&g_config.brokenRobots, &face::kBroken};

	// what it is called in the log, its picture in the game, the setting with the folder of its clips, its voices,
	// whether only the right half of the picture is the video, the part of the dam's screens, and the setting that
	// switches it on
	const VideoScreenInfo kHouseOnDamScreens = {
		"House on the dam's screens", "securitron\\mrhouse_neutral.dds", L"DamScreensClipDir",
		engine::kVoices_House, false, engine::kPart_DamHouse, &g_config.autoPlay};
	// Father Elijah in Dead Money: his videos don't exist yet, so nothing happens there
	const VideoScreenInfo kElijahFountain = {
		"Elijah's hologram", "nvdlc01_elijah-projector.dds", L"ElijahFountainClipDir",
		"\\nvdlc01maleuniqueelijah\\", false};
	const VideoScreenInfo kElijahVault = {
		"Elijah's vault screen", "nvdlc01_vault-seal.dds", L"ElijahVaultClipDir",
		"\\nvdlc01maleuniqueelijah\\", true};

	// what it is called in the log, its picture in the game, its screens, the setting that switches it on, the idle
	// that shows the face without an end, and those in which it talks
	const ScreenKeeperInfo kHouseOnBigScreen = {
		"House", "nvpenthousemetalconsolescreenhouse.dds", engine::kHouseScreens,
		&g_config.autoPlay, engine::kIdle_HouseWaits, {engine::kIdle_HouseTalks, engine::kIdle_HouseTalksToo}};
	const ScreenKeeperInfo kYesManOnBigScreen = {
		"yes man's big screen", "nvpenthousemetalconsolescreenyesman.dds", engine::kYesManScreens,
		&g_config.yesMan, engine::kIdle_YesManWaits, {engine::kIdle_YesManTalks, engine::kIdle_YesManTalksToo}};
}

const VideoScreenInfo kHouseAtDam = {
	"House at the dam", "securitron\\mrhouse_neutral.dds", L"DamClipDir", "\\robotvictor\\", false, nullptr,
	&g_config.autoPlay};

SoloFace& g_victor = *new SoloFace(kVictor);
SoloFace& g_jane = *new SoloFace(kJane);
SoloFace& g_marilyn = *new SoloFace(kMarilyn);
SoloFace& g_yesMan = *new SoloFace(kYesMan);
SoloFace& g_yesManScreen = *new SoloFace(kYesManScreen);

RobotGroup& g_police = *new RobotGroup(kPolice);
RobotGroup& g_army = *new RobotGroup(kArmy);
RobotGroup& g_muggy = *new RobotGroup(kMuggy);
RobotGroup& g_berserk = *new RobotGroup(kBerserk);
RobotGroup& g_noSignal = *new RobotGroup(kNoSignal);

HouseScreen& g_houseScreen = *new HouseScreen;
VideoScreen& g_houseAtDam = *new VideoScreen(kHouseAtDam);
VideoScreen& g_houseOnDamScreens = *new VideoScreen(kHouseOnDamScreens);
ScreenKeeper g_houseKeeper(kHouseOnBigScreen);
ScreenKeeper g_yesManKeeper(kYesManOnBigScreen);

SecurityCameras& g_securityCameras = *new SecurityCameras;
SettingsMenu g_settingsMenu;

namespace
{
	VideoScreen& g_elijahFountain = *new VideoScreen(kElijahFountain);
	VideoScreen& g_elijahVault = *new VideoScreen(kElijahVault);

	SoloFace* const kSoloFaces[] = {&g_victor, &g_jane, &g_marilyn, &g_yesMan, &g_yesManScreen};
	RobotGroup* const kRobotGroups[] = {&g_police, &g_army, &g_muggy, &g_berserk, &g_noSignal};
	VideoScreen* const kVideoScreens[] = {&g_houseAtDam, &g_houseOnDamScreens, &g_elijahFountain, &g_elijahVault};

	bool s_dataLoaded = false;
	bool s_fightLinesAllowed = false;

	// Lets the game choose from all of Victor's lines in a fight. Once, when the game has loaded its data.
	void AllowFightLines()
	{
		if (!g_config.victorAllLines)
			return;
		s_fightLinesAllowed = true;
		const int lines = engine::AllowAllFightLines();
		if (lines < 0)
			Log("victor: his fight lines aren't as expected; left as they are");
		else if (lines == 0)
			Log("victor: his fight lines are already marked as random, by YUP or another mod");
		else
			Log("victor: %d fight lines marked as random, so all of them can be heard", lines);
	}

	// Settings have been changed in the menu: they count at once. What was switched off gives the game its picture back
	// in its next frame.
	void ApplyChangedSettings(const std::vector<std::wstring>& changed)
	{
		const bool wasPlaying = g_config.autoPlay;
		LoadConfig();
		if (wasPlaying && !g_config.autoPlay)
			g_houseScreen.StopFollowing();
		for (const std::wstring& setting : changed)
		{
			for (SoloFace* face : kSoloFaces)
				face->Changed(setting.c_str());
			for (RobotGroup* group : kRobotGroups)
				group->Changed(setting.c_str());
			if (!_wcsicmp(setting.c_str(), L"CrtGlass") || !_wcsicmp(setting.c_str(), L"ScanLines"))
				for (FacelessPictures* pictures : AllFacelessPictures())
					pictures->MakeAgain();
		}
		if (s_dataLoaded && !s_fightLinesAllowed)
			AllowFightLines();
	}

	// The siren that has just been chosen in the menu is heard there.
	void PlayChosenSiren()
	{
		const int siren = g_config.sirenSounds.empty() ? 0 : g_config.sirenSounds[0] - '0';
		if (!sound_effects::PlaySirenInMenu(siren, g_config.sirenVolume))
			Log("menu: siren %d at %d %% can't be played", siren, g_config.sirenVolume);
	}

	// Whether a key has gone down since the last frame.
	bool KeyPressed(int key, bool& wasDown)
	{
		const bool isDown = key && (GetAsyncKeyState(key) & 0x8000) != 0;
		const bool pressed = isDown && !wasDown;
		wasDown = isDown;
		return pressed;
	}

	// The two keys for development, while the game is in front.
	void ReadKeys()
	{
		static bool playWasDown;
		static bool stopWasDown;
		DWORD process = 0;
		GetWindowThreadProcessId(GetForegroundWindow(), &process);
		if (process != GetCurrentProcessId())
			return;
		if (KeyPressed(g_config.playKey, playWasDown))
			g_houseScreen.PlayNextSpeech();
		if (KeyPressed(g_config.stopKey, stopWasDown))
			g_houseScreen.StopSpeech();
	}

	// Another game is about to be loaded, or this one left: nothing of the game may be held any longer.
	void LetGoOfEverything(const char* why)
	{
		for (SoloFace* face : kSoloFaces)
			face->Leave(why);
		g_pulseScramble.Leave();
		g_faceChanges.Leave();
		g_pictureRolls.Leave(why);
		g_randomGlitches.Leave();
		g_glassOverlays.Leave();
		g_bigScreenLight.Leave();
		g_lightBand.Leave();
		g_houseKeeper.Leave();
		g_yesManKeeper.Leave();
		g_deathScreen.Leave();
		for (RobotGroup* group : kRobotGroups)
			group->Leave(why);
		g_crackedScreens.Leave();
		for (VideoScreen* screen : kVideoScreens)
			screen->Leave(why);
		g_securityCameras.Leave(why);
		g_houseScreen.Leave(why);
	}
}

void StartScreenPresence()
{
	LoadConfig();
	g_settingsMenu.Open(SettingsFile(), PluginFolder() + L"\\..\\..\\Config\\ScreenPresenceMenu.ini");
}

// The order matters: who is there and what the game's animations want comes before the faces, which are drawn after it.
void RunFrame()
{
	const std::vector<std::wstring> changed = g_settingsMenu.TakeChanges(NowSeconds(), engine::GamePaused());
	if (!changed.empty())
		ApplyChangedSettings(changed);
	if (g_settingsMenu.TakeSirenChoice())
		PlayChosenSiren();
	ReadKeys();

	// the big screens: is the face to be seen, and what does Mr. House say?
	g_houseKeeper.Frame(NowSeconds(), engine::GamePaused());
	g_yesManKeeper.Frame(NowSeconds(), engine::GamePaused());
	if (g_config.autoPlay)
		g_houseScreen.Follow();

	// what the game's animations want to do to the screens
	g_pictureRolls.Frame(NowSeconds());
	g_glassOverlays.Frame(NowSeconds());
	g_bigScreenLight.Frame(NowSeconds());
	g_lightBand.Frame(NowSeconds());
	g_deathScreen.Frame(NowSeconds());
	g_crackleWatcher.Frame(NowSeconds());
	g_faceChanges.Frame(NowSeconds());
	g_pulseScramble.Frame(NowSeconds());
	g_nearestRobot.BeginFrame();

	// the faces of the robots
	for (SoloFace* face : kSoloFaces)
		face->Frame();
	for (RobotGroup* group : kRobotGroups)
		group->Frame();
	g_faceChanges.EndFrame();
	g_crackedScreens.EndFrame();

	// the videos, and the small screens beside Mr. House
	for (VideoScreen* screen : kVideoScreens)
		screen->Frame();
	g_securityCameras.Frame();
	g_houseScreen.Show();

	vegas_shaders::Frame(NowSeconds());
}

void HandleMessage(NVSEMessagingInterface::Message* message)
{
	switch (message->type)
	{
	case NVSEMessagingInterface::kMessage_MainGameLoop:
		RunFrame();
		break;
	case NVSEMessagingInterface::kMessage_DeferredInit:  // the game's data is loaded
		s_dataLoaded = true;
		AllowFightLines();
		vegas_shaders::LookForIt();
		if (!engine::ListenForPulses())
			Log("pulse: this xNVSE can't tell whom a magic effect hits; pulse weapons don't scramble the screens");
		break;
	case NVSEMessagingInterface::kMessage_PreLoadGame:
	case NVSEMessagingInterface::kMessage_ExitToMainMenu:
		LetGoOfEverything("game load/exit");
		break;
	case NVSEMessagingInterface::kMessage_ExitGame:
	case NVSEMessagingInterface::kMessage_ExitGame_Console:
		LetGoOfEverything("game load/exit");
		vegas_shaders::Leave();
		break;
	default:
		break;
	}
}

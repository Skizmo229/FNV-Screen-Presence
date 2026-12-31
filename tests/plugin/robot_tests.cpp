// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Tests the plugin on robots and on the screens that aren't Mr. House's big one, without the game: a piece of it is
// made up in memory (made_up_game/game.h), and the plugin's own frame function works on that, with a real Direct3D
// device.
//
//     robot_tests.exe <test> [arguments...]
//
// The list below says which tests there are and what they want to know. The runner calls them with the right arguments:
// python tools/sp.py test. Each writes the plugin's log (plugin.log) and its films into the folder in which it runs.
// Beside the program have to be the face files and a ScreenPresence.ini, and in the folder above it the settings as
// they are delivered (docs/TESTING.md).
//
// A new test is a function in a file of its own in robot_tests/, and an entry in this list and in the table of the
// runner (tools/screenpresence/testing/plugin_tests.py).
#include "robot_tests/dam_screens_test.h"
#include "robot_tests/death_film.h"
#include "robot_tests/death_screen_test.h"
#include "robot_tests/effects_test.h"
#include "robot_tests/fight_lines_test.h"
#include "robot_tests/glitch_films.h"
#include "robot_tests/glitches_test.h"
#include "robot_tests/group_test.h"
#include "robot_tests/house_console_test.h"
#include "robot_tests/life_test.h"
#include "robot_tests/packed_mod_test.h"
#include "robot_tests/screen_damage_test.h"
#include "robot_tests/screen_keeper_test.h"
#include "robot_tests/security_cameras_test.h"
#include "robot_tests/smoke_test.h"
#include "robot_tests/solo_face_test.h"
#include "robot_tests/vegas_shaders_test.h"
#include "robot_tests/video_screen_test.h"
#include "robot_tests/wrong_faces_test.h"
#include "shared/checks.h"
#include "util/log.h"
#include "util/random.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <vector>

namespace
{
	using Arguments = std::vector<std::wstring>;  // what comes after the name of the test

	constexpr const char* kVoices = "<a line of that robot> <its seconds> <another line> <a line of somebody else>";

	struct RobotTest
	{
		const char* name;
		const char* arguments;
		size_t argumentCount;
		void (*run)(const Arguments& arguments);
	};

	Voices VoicesFrom(const Arguments& arguments)
	{
		Voices voices;
		voices.line = Narrow(arguments[1]);
		voices.lineSeconds = _wtof(arguments[2].c_str());
		voices.anotherLine = Narrow(arguments[3]);
		voices.somebodyElses = Narrow(arguments[4]);
		return voices;
	}

	// Runs a test with the robots of the kind that is named first.
	void RunWithKind(const Arguments& arguments, void (*test)(const RobotKind&, const Voices&))
	{
		if (const RobotKind* kind = FindRobotKind(Narrow(arguments[0])))
			test(*kind, VoicesFrom(arguments));
		else
			Check(false, "there is no such kind of robot");
	}

	void RunSolo(const Arguments& arguments)
	{
		if (const SoloRobot* robot = FindSoloRobot(Narrow(arguments[0])))
			TestSoloFace(*robot, VoicesFrom(arguments));
		else
			Check(false, "there is no such robot");
	}

	const std::string kSoloArguments = std::string("victor|jane|marilyn|yes-man|yes-man-screen ") + kVoices;
	const std::string kGroupArguments = std::string("police|army|muggy|berserk ") + kVoices;
	const std::string kLifeArguments = std::string("police|army ") + kVoices;
	const std::string kEffectsArguments = std::string("police|army|berserk ") + kVoices;
	const std::string kDamageArguments = std::string("police|army ") + kVoices;
	const std::string kSmokeArguments = std::string("army|muggy ") + kVoices;

	const RobotTest kTests[] = {
		{"solo", kSoloArguments.c_str(), 5, RunSolo},
		{"group", kGroupArguments.c_str(), 5, [](const Arguments& given) { RunWithKind(given, TestGroup); }},
		{"life", kLifeArguments.c_str(), 5, [](const Arguments& given) { RunWithKind(given, TestLife); }},
		{"effects", kEffectsArguments.c_str(), 5, [](const Arguments& given) { RunWithKind(given, TestEffects); }},
		{"smoke", kSmokeArguments.c_str(), 5, [](const Arguments& given) { RunWithKind(given, TestSmoke); }},
		{"screen-damage", kDamageArguments.c_str(), 5,
		 [](const Arguments& given) { RunWithKind(given, TestScreenDamage); }},
		{"glitches", "", 0, [](const Arguments&) { TestGlitches(); }},
		{"death-screen", "", 0, [](const Arguments&) { TestDeathScreen(); }},
		{"house-console", "", 0, [](const Arguments&) { TestHouseConsole(); }},
		{"screen-keeper", "", 0, [](const Arguments&) { TestScreenKeeper(); }},
		{"vegas-shaders", "", 0, [](const Arguments&) { TestVegasShaders(); }},
		{"wrong-faces", "", 0, [](const Arguments&) { TestWrongFaces(); }},
		{"cameras", "", 0, [](const Arguments&) { TestSecurityCameras(); }},
		{"dam-screens", "<a line of Yes Man's>", 1,
		 [](const Arguments& given) { TestDamScreens(Narrow(given[0])); }},
		{"video-screen", "<folder of videos> <a line in it> <its seconds> whole|right-half", 4,
		 [](const Arguments& given) {
			 TestVideoScreen({given[0], given[1], _wtof(given[2].c_str()), given[3] == L"right-half"});
		 }},
		{"fight-lines", "<victor_fight_lines.txt>", 1, [](const Arguments& given) { TestFightLines(given[0]); }},
		{"packed", "main|videos", 1, [](const Arguments& given) { TestPackedMod(given[0] == L"videos"); }},
		// not tests: they only make films
		{"death-film", kGroupArguments.c_str(), 5, [](const Arguments& given) { RunWithKind(given, FilmDeaths); }},
		{"glitch-film", "<seconds> <any number>", 2,
		 [](const Arguments& given) { FilmRobotsWithGlitches(_wtof(given[0].c_str()), _wtoi(given[1].c_str())); }},
		{"glitch-shapes-film", "<name of a face file> roll|light", 2,
		 [](const Arguments& given) { FilmGlitchShapes(given[0], given[1] == L"light"); }},
	};

	const RobotTest* FindTest(const std::string& name, size_t argumentCount)
	{
		for (const RobotTest& test : kTests)
		{
			if (name == test.name && argumentCount == test.argumentCount)
				return &test;
		}
		return nullptr;
	}

	void ShowUsage()
	{
		printf("robot_tests.exe <test> [arguments...], one of:\n");
		for (const RobotTest& test : kTests)
			printf("    %-20s%s\n", test.name, test.arguments);
	}
}

// The random numbers are the same in every run, so that what a test has seen can be repeated. To look for a check that
// fails by chance, other numbers can be had: SCREEN_PRESENCE_SEED=<number> in the environment.
static void SeedRandomNumbers()
{
	const char* wanted = getenv("SCREEN_PRESENCE_SEED");
	const unsigned seed = wanted ? static_cast<unsigned>(atoi(wanted)) : 1;
	RandomSource().seed(seed);
	Tell("random numbers from seed %u", seed);
}

int wmain(int count, wchar_t** words)
{
	constexpr int kBeforeArguments = 2;
	constexpr int kWrongUsage = 2;
	constexpr int kCouldNotRun = 3;
	const Arguments arguments(words + (std::min)(count, kBeforeArguments), words + count);
	const RobotTest* test = count > 1 ? FindTest(Narrow(words[1]), arguments.size()) : nullptr;
	if (!test)
	{
		ShowUsage();
		return kWrongUsage;
	}
	OpenLog(L"plugin.log");
	SeedRandomNumbers();
	try
	{
		test->run(arguments);
	}
	catch (const std::exception& problem)
	{
		Check(false, problem.what());
		return kCouldNotRun;
	}
	return FinishChecks();
}

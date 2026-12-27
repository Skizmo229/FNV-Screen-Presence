// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See dam_screens_test.h.
#include "dam_screens_test.h"

#include "engine/game_data.h"
#include "made_up_game/game.h"
#include "made_up_game/graphics.h"
#include "made_up_game/made_up_time.h"
#include "made_up_game/model.h"
#include "screen_presence.h"
#include "settings/config.h"
#include "shared/checks.h"
#include "shared/files.h"
#include "shared/film.h"
#include "shared/picture.h"
#include "shared/texture_number.h"

#include <memory>

namespace
{
	using namespace made_up_game;

	constexpr int kTextureSize = 1024;

	// A screen at the dam. It has a part for each face, and the game's animations light one of them.
	struct DamScreen
	{
		DamScreen(uint32_t id, GameObject& room, float east) : reference(id, room)
		{
			root.SetChildren({&node});
			node.SetChildren({&house, &yesMan});
			house.SetMaterial(&houseLight);
			yesMan.SetMaterial(&yesManLight);
			reference.SetModel(&root);
			reference.MoveTo(east);
		}

		void LightHouse(bool isLit) { houseLight.SetLight(isLit ? kLit : 0); }
		void LightYesMan(bool isLit) { yesManLight.SetLight(isLit ? kLit : 0); }

		static constexpr float kLit = 0.037f;

		Reference reference;
		ModelRoot root{reference};
		Node node{"Screens"};
		Part house{"scren_house05:0"};
		Part yesMan{"scren_yes05:0"};
		Material houseLight;
		Material yesManLight;
	};

	class DamScreensTest
	{
	public:
		explicit DamScreensTest(const std::string& yesMansLine);
		void Run();

	private:
		void ArriveBeforeTheEnd();
		void ShareWithRobot();
		void GiveBackAfterRobot();
		void ShowHouse();
		void ShowYesMan();
		void LetYesManTalk();
		void Leave();

		void StandAt(float east) { game_.player.MoveTo(east); }
		int CountChangesOfHouse(double seconds, VideoScreen& robot);

		static constexpr float kPanelEast = 20400;
		static constexpr float kFarAway = -90000;

		Game game_;
		Graphics graphics_;
		GameTexture house_{graphics_, "textures\\creatures\\securitron\\MrHouse_Neutral.dds"};
		GameTexture yesMan_{graphics_, "textures\\creatures\\securitron\\YesMan_Neutral.dds"};
		DamScreen panel_{engine::kDamScreens[0], game_.room, kPanelEast};
		DamScreen wall_{0x0015F3FE, game_.room, kPanelEast + 400};
		DamScreen furtherWall_{0x0015F990, game_.room, kPanelEast + 800};
		OwnSettings settings_{BesideProgram(L"ScreenPresence.ini"), L"settings.ini"};
		Frames frames_;
		Film film_;
		int frameCount_ = 0;
		const std::string yesMansLine_;
	};

	DamScreensTest::DamScreensTest(const std::string& yesMansLine) : yesMansLine_(yesMansLine)
	{
		ListTextures({&house_, &yesMan_});
		for (DamScreen* screen : {&panel_, &wall_, &furtherWall_})
			game_.Add(screen->reference);
		frames_.afterFrame = [this] {
			Picture seen;
			if (frameCount_++ % 2 == 0 && ReadTexture(house_.Shown(), 0, seen))
				film_.Add(seen);
		};
	}

	void DamScreensTest::Run()
	{
		ArriveBeforeTheEnd();
		ShareWithRobot();
		GiveBackAfterRobot();
		ShowHouse();
		ShowYesMan();
		LetYesManTalk();
		Leave();
		frames_.TellDurations();
	}

	void DamScreensTest::ArriveBeforeTheEnd()
	{
		const std::wstring robotsVideos = settings_.Get(L"DamClipDir");
		settings_.Set(L"DamClipDir", L"");  // his robot comes later: see ShareWithRobot
		LoadConfig();
		g_config.clipFolder = FolderWithoutVideos();  // and his big screen isn't here
		StandAt(kPanelEast - 100);
		frames_.Run(2);
		Check(house_.ShowsOriginal() && yesMan_.ShowsOriginal(),
		      "the dam, before the override chip: its screens are off, and nothing happens");
		settings_.Set(L"DamClipDir", robotsVideos);
	}

	// Lets time pass for his robot too, and says how often the picture has changed hands in it.
	int DamScreensTest::CountChangesOfHouse(double seconds, VideoScreen& robot)
	{
		int changes = 0;
		int before = NumberOf(house_.Shown());
		for (double passed = 0; passed < seconds - 1e-6; passed += Frames::kSeconds)
		{
			robot.Frame();
			frames_.Run(Frames::kSeconds);
			const int now = NumberOf(house_.Shown());
			changes += now != before;
			before = now;
		}
		return changes;
	}

	// In the game his robot stands beside the screens when those come on. If both drew on the same picture, the game's
	// own would be lost in the end.
	void DamScreensTest::ShareWithRobot()
	{
		VideoScreen& robot = *new VideoScreen(kHouseAtDam);  // may never be destroyed
		CountChangesOfHouse(2, robot);
		const int ofRobot = NumberOf(house_.Shown());
		panel_.LightHouse(true);
		int changes = CountChangesOfHouse(4, robot);
		Tell("his robot, then the screens: the picture has changed hands %d times", changes);
		// for a moment it is the game's own, until the other video is there
		Check(ofRobot != NumberOf(house_.Original()) && !house_.ShowsOriginal() &&
		          NumberOf(house_.Shown()) != ofRobot && changes <= 2,
		      "his robot gives the picture to the dam's screens, and they don't fight over it");
		panel_.LightHouse(false);
		changes = CountChangesOfHouse(4, robot);
		Tell("and back: %d times", changes);
		Check(!house_.ShowsOriginal() && changes <= 2, "and gets it back when they go off");
		StandAt(kFarAway);
		robot.Leave("test");
	}

	void DamScreensTest::GiveBackAfterRobot()
	{
		frames_.Run(3.8);
		Check(house_.ShowsOriginal() && house_.HoldersOfOriginal() == 1,
		      "in the end the game has its own picture again, and nobody else holds it");
	}

	void DamScreensTest::ShowHouse()
	{
		StandAt(kPanelEast - 100);
		panel_.LightHouse(true);
		film_ = Film("dam.mp4", kTextureSize, kTextureSize, 25);
		frames_.Run(4);
		Picture before;
		Picture after;
		const bool isThere = ReadTexture(house_.Shown(), 0, before);
		frames_.Run(1.5);
		ReadTexture(house_.Shown(), 0, after);
		const bool isRightSize = before.width == kTextureSize && after.width == kTextureSize;
		const double movement = isRightSize ? Difference(after, before, kGreen) : 0;
		Tell("he moves by %.2f", movement);
		Check(isThere && isRightSize && movement > 0.15,
		      "Mr. House turns up on the control panel: he moves there");
		Check(yesMan_.ShowsOriginal(), "and Yes Man, who isn't lit, isn't drawn");
		StandAt(kPanelEast + 700);
		furtherWall_.LightHouse(true);
		frames_.Run(2);
		Check(!house_.ShowsOriginal(), "he's also on the walls");
		film_.Close();
	}

	void DamScreensTest::ShowYesMan()
	{
		panel_.LightHouse(false);
		furtherWall_.LightHouse(false);
		panel_.LightYesMan(true);
		wall_.LightYesMan(true);
		StandAt(kPanelEast + 100);
		frames_.Run(5);
		Check(house_.ShowsOriginal(), "in the other ending he isn't there");
		Picture seen;
		ReadTexture(yesMan_.Shown(), 0, seen);
		Check(!yesMan_.ShowsOriginal() && seen.width == kTextureSize, "Yes Man is, and he's drawn live");
	}

	void DamScreensTest::LetYesManTalk()
	{
		constexpr RECT kMouth = {300, 540, 740, 860};
		constexpr double kOther = 2.5;
		constexpr int kLooks = 20;
		PlayingSound* voice = game_.audio.Start(VoicePath("RobotYesMan", yesMansLine_), VoiceState::kHeard);
		Picture before;
		ReadTexture(yesMan_.Shown(), 0, before);
		int changes = 0;
		for (int i = 0; i < kLooks; ++i)
		{
			frames_.Run(0.12);
			Picture now;
			ReadTexture(yesMan_.Shown(), 0, now);
			changes += Difference(now, before, kGreen, kMouth, 4) > kOther;
			before = now;
		}
		game_.audio.End(voice);
		Tell("his mouth has changed in %d of %d pictures", changes, kLooks);
		Check(changes > 8, "he speaks from the control panel: his lips move");
	}

	void DamScreensTest::Leave()
	{
		StandAt(kFarAway);
		frames_.Run(3.8);
		Check(yesMan_.ShowsOriginal(), "gone: the game's picture is back");
	}
}

void TestDamScreens(const std::string& yesMansLine)
{
	const auto test = std::make_unique<DamScreensTest>(yesMansLine);
	test->Run();
}

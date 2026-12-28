// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See screen_keeper_test.h. Only the two screen keepers run, 60 times a second.
#include "screen_keeper_test.h"

#include "engine/game_data.h"
#include "made_up_game/animations.h"
#include "made_up_game/game.h"
#include "made_up_game/idle_manager.h"
#include "made_up_game/made_up_time.h"
#include "made_up_game/model.h"
#include "screen_presence.h"
#include "settings/config.h"
#include "shared/checks.h"

#include <cmath>
#include <utility>

namespace
{
	using namespace made_up_game;

	constexpr double kFrameSeconds = 1 / 60.0;

	// One of the three pictures that lie on top of each other on a big screen. No Direct3D is needed for them: only
	// their names and how much is seen of them count.
	struct ScreenPicture
	{
		ScreenPicture(const char* part, const char* path) : glass(part)
		{
			texture.At<const char*>(engine::kSourceTexture_Path) = path;
			shader.SetTexture(texture);
			glass.SetShader(&shader);
			glass.SetMaterial(&material);
		}

		Part glass;
		PictureShader shader;
		// By an animation, as in the game; or directly, as if its controllers couldn't be found.
		void SetAlpha(float alpha, bool byAnimation)
		{
			if (byAnimation)
				fade.Write(alpha);
			else
				material.SetAlpha(alpha);
		}

		Material material;
		FadeAnimation fade{material};
		NiObject texture{engine::kVtbl_NiSourceTexture};
	};

	enum class Face
	{
		kHouse,
		kYesMan
	};

	// A big screen. For the game it is an actor. As in the game's model, Mr. House's picture is on the part called
	// ConnectionLost, and the other way round.
	struct BigScreen
	{
		BigScreen(uint32_t id, GameObject& room, Face face) : actor(id, room), face(face)
		{
			root.SetChildren({&node});
			node.SetChildren({&house.glass, &connectionLost.glass, &yesMan.glass, nullptr});
			actor.SetModel(&root);
			if (HasAnimations())
				return;
			for (ScreenPicture* picture : {&house, &connectionLost, &yesMan})
				picture->material.At<void*>(engine::kNiObjectNET_Controllers) = nullptr;
		}

		// Only Mr. House's screen has them here, so that both cases are tested.
		bool HasAnimations() const { return face == Face::kHouse; }

		ScreenPicture& ItsPicture() { return face == Face::kHouse ? house : yesMan; }

		// What the game's animations show: the face while one of its idles plays; otherwise "Connection Lost".
		void ShowFace(GameObject& idle) { Show(1, &idle); }
		void ShowConnectionLost(GameObject* idle = nullptr) { Show(0, idle); }

		Actor actor;
		const Face face;
		ModelRoot root{actor};
		Node node{"Screens"};
		ScreenPicture house{"##ConnectionLost:0",
		                    "textures\\dungeons\\nvlucky38\\NVPenthouseMetalConsoleScreenHouse.dds"};
		ScreenPicture connectionLost{"##HouseScree:0",
		                             "textures\\dungeons\\nvlucky38\\NVPenthouseMetalConsoleScreenLost.dds"};
		ScreenPicture yesMan{"##YesMan:0", "textures\\dungeons\\nvlucky38\\NVPenthouseMetalConsoleScreenYesMan.dds"};

	private:
		void Show(float visibility, GameObject* idle)
		{
			for (ScreenPicture* picture : {&house, &yesMan})
				picture->SetAlpha(picture == &ItsPicture() ? visibility * 2 : 0, HasAnimations());
			connectionLost.SetAlpha(visibility > 0 ? 0 : 1.01f, HasAnimations());  // as the animations have it
			actor.SetIdle(idle);
		}
	};

	class ScreenKeeperTest
	{
	public:
		ScreenKeeperTest();
		void Run();

	private:
		void LeaveVisibleFaceAlone();
		void BringFaceBack();
		void HoldFace();
		void LeaveWhatGameWants();
		void DoNothingWhenAway();
		void TryAgain();
		void MeetOddScreen();
		void BringYesManBack();

		void RunFrames(double seconds);
		double SecondsHidden(BigScreen& screen, double seconds);
		bool IsLeftAlone(double seconds);
		void ForgetRequests() { idles_.requests = {}; }

		Game game_;
		IdleManager idles_;
		GameObject houseWaits_;
		GameObject houseTalks_;
		GameObject houseTalksToo_;
		GameObject connectionLost_;  // the idle that scripts play for that
		GameObject yesManWaits_;
		GameObject yesManTalks_;
		GameObject otherRoom_;
		BigScreen house_{engine::kHouseScreens[0], game_.room, Face::kHouse};
		BigScreen yesMan_{engine::kYesManScreens[0], game_.room, Face::kYesMan};
		bool isPaused_ = false;
	};

	ScreenKeeperTest::ScreenKeeperTest()
	{
		constexpr uint8_t kIdleGroup = 7;
		constexpr uint8_t kLoopFlag = 0x40;  // not a part of the group: the plugin has to leave it out
		constexpr uint32_t kConnectionLost = 0x001600E8;
		const std::pair<uint32_t, GameObject*> forms[] = {
			{engine::kIdle_HouseWaits, &houseWaits_},   {engine::kIdle_HouseTalks, &houseTalks_},
			{engine::kIdle_HouseTalksToo, &houseTalksToo_}, {kConnectionLost, &connectionLost_},
			{engine::kIdle_YesManWaits, &yesManWaits_}, {engine::kIdle_YesManTalks, &yesManTalks_},
		};
		for (const auto& [id, idle] : forms)
		{
			const bool isEndless = idle == &houseWaits_ || idle == &yesManWaits_;
			idle->At<uint8_t>(engine::kIdleForm_Group) = isEndless ? kLoopFlag : kIdleGroup;
			game_.AddForm(id, *idle);
		}
		game_.Add(house_.actor);
		game_.Add(yesMan_.actor);
		yesMan_.actor.SetDestroyed(true);
	}

	void ScreenKeeperTest::Run()
	{
		idles_.choice = &houseTalks_;
		LeaveVisibleFaceAlone();
		BringFaceBack();
		HoldFace();
		LeaveWhatGameWants();
		DoNothingWhenAway();
		TryAgain();
		MeetOddScreen();
		BringYesManBack();
	}

	void ScreenKeeperTest::RunFrames(double seconds)
	{
		for (int left = static_cast<int>(ceil(seconds / kFrameSeconds - 1e-6)); left > 0; --left)
		{
			for (ScreenKeeper* keeper : {&g_houseKeeper, &g_yesManKeeper})
				keeper->Frame(TimeNow(), isPaused_);
			AdvanceTime(kFrameSeconds);
		}
	}

	// Lets so much time pass, and says how long the face was hidden in it.
	double ScreenKeeperTest::SecondsHidden(BigScreen& screen, double seconds)
	{
		double hidden = 0;
		for (double passed = 0; passed < seconds; passed += kFrameSeconds)
		{
			RunFrames(kFrameSeconds);
			if (screen.ItsPicture().material.Alpha() < 0.5f)
				hidden += kFrameSeconds;
		}
		return hidden;
	}

	// In that time nothing is played.
	bool ScreenKeeperTest::IsLeftAlone(double seconds)
	{
		RunFrames(seconds);
		return !idles_.requests.plays;
	}

	void ScreenKeeperTest::LeaveVisibleFaceAlone()
	{
		house_.ShowFace(houseWaits_);
		Check(IsLeftAlone(5) && !idles_.requests.choices, "he's on his screen: nothing is done");
		house_.ShowConnectionLost();
		RunFrames(0.1);
		house_.ShowFace(houseWaits_);
		Check(IsLeftAlone(2), "the game changes from one of his idles to the next: nothing is done");
	}

	void ScreenKeeperTest::BringFaceBack()
	{
		constexpr int kAtOnce = 3;
		const IdleManager::Requests& requests = idles_.requests;
		idles_.onPlay = [this] { house_.ShowFace(houseWaits_); };
		house_.ShowConnectionLost();
		double hidden = SecondsHidden(house_, 4);
		Tell("hidden for %.2f s", hidden);
		Check(requests.plays == 1 && hidden < 0.3, "Connection Lost although he's there: he's back at once");
		Check(requests.idle == &houseWaits_ && requests.actor == &house_.actor &&
		          requests.animations == &house_.actor.Animations() && requests.group == 0 &&
		          requests.when == kAtOnce && !requests.stops,
		      "with his endless idle, asked for as the game wants it");
		house_.ShowConnectionLost(&connectionLost_);
		hidden = SecondsHidden(house_, 4);
		Check(requests.plays == 2 && hidden < 0.3,
		      "also when a script has played Connection Lost, but he's still there");
	}

	// While the game changes from one idle to the next, it shows "Connection Lost" for a moment.
	void ScreenKeeperTest::HoldFace()
	{
		const Material& lost = house_.connectionLost.material;
		house_.ShowConnectionLost();
		RunFrames(kFrameSeconds);
		const bool isHeld = house_.house.material.Alpha() == 2 && lost.Alpha() == 0;
		Check(isHeld && SecondsHidden(house_, 2) == 0 && lost.Alpha() == 0,
		      "until he is back, he stays on the screen, and Connection Lost isn't seen at all");

		house_.ShowConnectionLost();
		RunFrames(kFrameSeconds);
		g_houseKeeper.Leave();
		Check(house_.house.fade.IsUntouched() && house_.connectionLost.fade.IsUntouched() &&
		          house_.house.material.Alpha() == 0 && lost.Alpha() > 1 && house_.house.material.Holders() == 1,
		      "when the player leaves, everything is as the game made it");
		house_.ShowFace(houseWaits_);
		RunFrames(0.5);
	}

	void ScreenKeeperTest::LeaveWhatGameWants()
	{
		ForgetRequests();
		idles_.choice = &connectionLost_;
		house_.ShowConnectionLost();
		Check(IsLeftAlone(20) && idles_.requests.choices > 5,
		      "the game wants Connection Lost (he's dead, or an enemy): it stays");
		idles_.choice = nullptr;
		Check(IsLeftAlone(5), "also when it has no idle for him at all");
		idles_.choice = &houseTalksToo_;
		house_.actor.SetDestroyed(true);
		ForgetRequests();
		Check(IsLeftAlone(10) && !idles_.requests.choices, "his screen has been switched off for good: it stays");
		house_.actor.SetDestroyed(false);
	}

	void ScreenKeeperTest::DoNothingWhenAway()
	{
		game_.player.EnterRoom(otherRoom_);
		Check(IsLeftAlone(10) && !idles_.requests.choices, "in another room nothing is done");
		game_.player.EnterRoom(game_.room);
		isPaused_ = true;
		Check(IsLeftAlone(10), "nor while the game is paused");
		isPaused_ = false;
		g_config.autoPlay = false;
		Check(IsLeftAlone(10), "nor when Mr. House is switched off in the menu");
		g_config.autoPlay = true;
	}

	void ScreenKeeperTest::TryAgain()
	{
		int plays = 0;
		idles_.onPlay = [this, &plays] {
			if (++plays == 2)
				house_.ShowFace(houseWaits_);
		};
		ForgetRequests();
		const double hidden = SecondsHidden(house_, 6);
		Check(idles_.requests.plays == 2 && idles_.requests.stops == 1 && hidden < 1.3,
		      "if it doesn't help, what plays is stopped first, and then it does");
		idles_.onPlay = nullptr;
		house_.ShowConnectionLost();
		ForgetRequests();
		RunFrames(60);
		Tell("%d tries in a minute", idles_.requests.plays);
		Check(idles_.requests.plays > 5 && idles_.requests.plays < 20, "if nothing helps, it's tried now and then");
	}

	void ScreenKeeperTest::MeetOddScreen()
	{
		constexpr uint32_t kFarLevel = 3;
		house_.actor.SetProcessLevel(kFarLevel);
		ForgetRequests();
		Check(IsLeftAlone(10), "not while he's too far away for the game to move him");
		house_.actor.RemoveProcess();
		RunFrames(10);
		house_.connectionLost.shader.At<void*>(engine::kShader_Texture) = reinterpret_cast<void*>(0x10);
		Check(IsLeftAlone(10), "things that aren't as expected don't crash it");
	}

	void ScreenKeeperTest::BringYesManBack()
	{
		house_.actor.SetDestroyed(true);
		yesMan_.actor.SetDestroyed(false);
		idles_.choice = &yesManTalks_;
		idles_.onPlay = [this] { yesMan_.ShowFace(yesManWaits_); };
		yesMan_.ShowConnectionLost();
		ForgetRequests();
		const double hidden = SecondsHidden(yesMan_, 5);
		Check(idles_.requests.plays == 1 && hidden < 0.3 && idles_.requests.idle == &yesManWaits_ &&
		          idles_.requests.actor == &yesMan_.actor,
		      "Yes Man in the mainframe: the same for him");
	}
}

void TestScreenKeeper()
{
	static ScreenKeeperTest test;
	test.Run();
}

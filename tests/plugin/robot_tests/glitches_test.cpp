// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See glitches_test.h. The steps follow each other in one scene, but each begins with the usual settings.
#include "glitches_test.h"

#include "engine/game_data.h"
#include "glitch_scene.h"
#include "made_up_game/made_up_time.h"
#include "plugin_insides.h"
#include "settings/config.h"
#include "shared/checks.h"
#include "test_settings.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>

namespace
{
	using namespace made_up_game;
	using Event = GlitchScene::Event;

	constexpr int kWatched = GlitchScene::kWatched;

	// So long that chance hardly matters any more for what is counted: after half an hour the average pause can still
	// be 0.4 s off.
	constexpr int kHalfHours = 4;
	constexpr double kHalfHourSeconds = 1800;

	class GlitchesTest
	{
	public:
		void Run();

	private:
		// the random glitches
		void WatchTwoHours();
		void CheckOrderAndPauses();
		void CheckRobotsApart();
		void CheckCrackles();
		void LeaveStillFacesAlone();
		void SwitchOffKinds();
		void DrawOneLive();
		void SwitchOffAll();
		void ChangeStrengthAndLength();

		// the movements of the game
		void ShowRollsOfHits();
		void ShowOriginal();

		// what belongs to the game
		void GiveLightBack();
		void LeaveLightOfDeadAlone();
		void LeaveOwnCracklesAlone();
		void LoseRobots();
		void MeetOddRobots();

		bool AllRollsAreSeen(int atLeast) const;
		bool HasOwnLight(int robot) const;

		GlitchScene scene_;
		GameObject idle_;            // a form
		GameObject somethingElse_;   // that is in the place of a robot in the game's list
	};

	void GlitchesTest::Run()
	{
		UseUsualSettings();
		WatchTwoHours();
		LeaveStillFacesAlone();
		SwitchOffKinds();
		DrawOneLive();
		SwitchOffAll();
		ChangeStrengthAndLength();
		ShowRollsOfHits();
		ShowOriginal();
		GiveLightBack();
		LeaveLightOfDeadAlone();
		LeaveOwnCracklesAlone();
		LoseRobots();
		MeetOddRobots();
	}

	// ---------------------------------------------------------------- the random glitches

	void GlitchesTest::WatchTwoHours()
	{
		scene_.StartAnew();
		scene_.Run(kHalfHours * kHalfHourSeconds);
		scene_.TellAll("as it comes, 2 hours");
		CheckOrderAndPauses();
		CheckRobotsApart();
		CheckCrackles();
	}

	bool AreAllDifferent(const Event& a, const Event& b, const Event& c)
	{
		return a.kind != b.kind && a.kind != c.kind && b.kind != c.kind;
	}

	void GlitchesTest::CheckOrderAndPauses()
	{
		bool areEnough = true;
		bool isOrderRight = true;
		double shortest = 99;
		double longest = 0;
		double sum = 0;
		int pauses = 0;
		for (int robot = 0; robot < GlitchScene::kDrawnFaces; ++robot)
		{
			const std::vector<Event> its = scene_.EventsOf(robot);
			areEnough = areEnough && its.size() > 75 * kHalfHours && its.size() < 100 * kHalfHours;
			for (size_t i = 0; i + 2 < its.size(); i += 3)
				isOrderRight = isOrderRight && AreAllDifferent(its[i], its[i + 1], its[i + 2]);
			for (size_t i = 1; i < its.size(); ++i)
			{
				const double pause = its[i].at - its[i - 1].at;
				isOrderRight = isOrderRight && its[i].kind != its[i - 1].kind;
				shortest = (std::min)(shortest, pause);
				longest = (std::max)(longest, pause);
				sum += pause;
				++pauses;
			}
		}
		Tell("from one to the next: %.1f to %.1f s, on average %.2f", shortest, longest, sum / pauses);
		Check(areEnough && isOrderRight,
		      "every robot: a slip, a roll and a light drop in random order, all three before one comes again, and "
		      "never the same twice in a row");
		// the average is 20.7 with these five robots: at the beginning of the time in which a robot can have its turn,
		// others more often have theirs than at its end
		Check(shortest > 15.8 && longest < 24.3 && fabs(sum / pauses - 20) < 1,
		      "16 to 24 seconds from one to the next; on average a little more than 20, because each waits for a "
		      "moment "
		      "in which no other has its turn");
	}

	void GlitchesTest::CheckRobotsApart()
	{
		std::vector<Event> all = scene_.events;
		std::sort(all.begin(), all.end(), [](const Event& a, const Event& b) { return a.at < b.at; });
		double closest = 99;
		for (size_t i = 1; i < all.size(); ++i)
		{
			if (all[i].robot != all[i - 1].robot)
				closest = (std::min)(closest, all[i].at - all[i - 1].at);
		}
		Tell("two robots at least %.2f s apart", closest);
		Check(closest > 1, "never two of them in the same moment");
	}

	void GlitchesTest::CheckCrackles()
	{
		// the last watched robot shares its picture with another one, whose glitches crackle as well
		const int mostUnseen = static_cast<int>(scene_.EventsOf(kWatched - 1).size()) + 3;
		const int seen = static_cast<int>(scene_.events.size());
		Check(!scene_.gameCracklesHeard && scene_.gameCracklesStopped > 300 * kHalfHours &&
		          abs(scene_.OurCrackles() - seen) <= mostUnseen,
		      "the game's own rolls and flicker aren't seen, nor heard; each glitch crackles once");

		const std::vector<RequestedSound>& crackles = scene_.game.audio.requested;
		std::map<std::string, int> files;
		bool isNeverTwice = true;
		for (size_t i = 0; i < crackles.size(); ++i)
		{
			++files[crackles[i].file];
			isNeverTwice = isNeverTwice && (i == 0 || crackles[i].file != crackles[i - 1].file);
		}
		const auto isRarer = [](const auto& a, const auto& b) { return a.second < b.second; };
		const auto [rarest, commonest] = std::minmax_element(files.begin(), files.end(), isRarer);
		Tell("the five crackles: %d to %d times each", rarest->second, commonest->second);
		Check(isNeverTwice && files.size() == 5 && commonest->second - rarest->second <= 1,
		      "the five crackles: all of them before one comes again");
	}

	void GlitchesTest::LeaveStillFacesAlone()
	{
		scene_.facesAreDrawn = false;
		scene_.StartAnew();
		scene_.Run(400);
		scene_.TellAll("without our faces, 400 s");
		const int rolls = scene_.Count(GlitchScene::kRoll);
		Check(!scene_.Count(GlitchScene::kSlip) && rolls > 20 &&
		          abs(rolls - scene_.Count(GlitchScene::kLightDrop)) <= 8,
		      "one with the game's own still face can't slip: the other two take turns");
		scene_.facesAreDrawn = true;
	}

	void GlitchesTest::SwitchOffKinds()
	{
		g_config.glitchRolls = false;
		scene_.StartAnew();
		scene_.Run(300);
		Check(!scene_.Count(GlitchScene::kRoll) && scene_.Count(GlitchScene::kSlip) > 10 &&
		          scene_.Count(GlitchScene::kLightDrop) > 15,
		      "GlitchRolls=0: only the others");
	}

	bool IsOnceInSixSeconds(int count)
	{
		return count >= 15 && count <= 21;  // in two minutes
	}

	// Behind the curved glass, whoever draws a face rolls its picture himself. The texture, with the glass painted on
	// it, stays where it is.
	void GlitchesTest::DrawOneLive()
	{
		g_config.glitchRolls = true;
		g_config.glitchSlips = false;
		g_config.glitchLights = false;
		g_config.glitchFrom = 6;
		g_config.glitchTo = 6;
		scene_.StartAnew();
		scene_.Run(5);
		scene_.events.clear();
		scene_.Run(120);
		scene_.TellAll("only rolls, every 6 s, 2 minutes");
		Check(!scene_.Count(GlitchScene::kSlip) && !scene_.Count(GlitchScene::kLightDrop) &&
		          IsOnceInSixSeconds(static_cast<int>(scene_.EventsOf(0).size())),
		      "only one kind, and another time: that comes again and again");

		scene_.drawnLive = 0;
		scene_.StartAnew();
		scene_.Run(5);
		scene_.events.clear();
		scene_.rollsInDrawing = 0;
		scene_.Run(120);
		const size_t ofItsTexture = scene_.EventsOf(0).size();
		const size_t ofNextTexture = scene_.EventsOf(1).size();
		const int inDrawing = scene_.rollsInDrawing;
		scene_.drawnLive = GlitchScene::kNobody;
		scene_.Run(5);
		scene_.events.clear();
		scene_.Run(60);
		const size_t afterwards = scene_.EventsOf(0).size();
		Tell("one is drawn live: his texture rolls %zu times, his picture behind the glass %d times (squeezed by up to "
		     "%.0f %%), the next one's texture %zu times; not drawn any more: %zu times in 60 s",
		     ofItsTexture, inDrawing, scene_.farthestInDrawing * 100, ofNextTexture, afterwards);
		Check(!ofItsTexture && IsOnceInSixSeconds(inDrawing) && scene_.farthestInDrawing > 0.3f && ofNextTexture >= 15,
		      "drawn live, the picture rolls behind the glass and the glass stands still; the others roll as before");
		Check(afterwards >= 7, "when nobody draws him any more, his texture rolls again");
	}

	void GlitchesTest::SwitchOffAll()
	{
		g_config.screenGlitches = false;
		scene_.StartAnew();
		scene_.Run(120);
		Check(scene_.events.empty() && !scene_.OurCrackles() && !scene_.gameCracklesHeard,
		      "ScreenGlitches=0: nothing at all");
		UseUsualSettings();
	}

	// How far the light of a glass drops, and for how long all together, in 40 s with a drop every 5 s.
	struct Darkness
	{
		double deepestPercent = 0;
		int pictures = 0;
	};

	Darkness MeasureDarkness(GlitchScene& scene)
	{
		constexpr double kPictureSeconds = 1 / 60.0;
		constexpr int kPictures = 40 * 60;
		constexpr float kUsual = engine::kRobotGlassLight;
		g_config.glitchSlips = false;
		g_config.glitchRolls = false;
		g_config.glitchFrom = 5;
		g_config.glitchTo = 5;
		scene.StartAnew();
		Darkness darkness;
		for (int i = 0; i < kPictures; ++i)
		{
			scene.Run(kPictureSeconds);
			const float light = scene.robots[0].material.Light();
			darkness.deepestPercent = (std::max)(darkness.deepestPercent,
			                                     100 * (1 - light / static_cast<double>(kUsual)));
			darkness.pictures += light < kUsual - 0.0005f;
		}
		return darkness;
	}

	void GlitchesTest::ChangeStrengthAndLength()
	{
		const Darkness usual = MeasureDarkness(scene_);
		g_config.glitchStrength = 200;
		const Darkness deeper = MeasureDarkness(scene_);
		g_config.glitchStrength = 100;
		g_config.glitchLength = 200;
		const Darkness longer = MeasureDarkness(scene_);
		Tell("the light drops by %.0f %%, with strength 200 by %.0f %%; dark for %d pictures in 40 s, with length 200 "
		     "%d",
		     usual.deepestPercent, deeper.deepestPercent, usual.pictures, longer.pictures);
		Check(fabs(usual.deepestPercent - 34) < 1 && fabs(deeper.deepestPercent - 68) < 2 &&
		          longer.pictures > 1.5 * usual.pictures,
		      "strength and length count for the light");
		UseUsualSettings();
	}

	// ---------------------------------------------------------------- the movements of the game

	// Every roll of the game was seen, and each robot had so many at least.
	bool GlitchesTest::AllRollsAreSeen(int atLeast) const
	{
		for (int i = 0; i < kWatched; ++i)
		{
			if (scene_.RollsSeen(i) != scene_.RollsOfGame(i) || scene_.RollsOfGame(i) < atLeast)
				return false;
		}
		return true;
	}

	void GlitchesTest::ShowRollsOfHits()
	{
		constexpr double kTwice = 27;             // seconds: as long as the movement takes twice
		constexpr double kUntilAllIsOver = 9;     // what they show late
		constexpr uint32_t kTwitchInAddOn = 0x05000000 | engine::kIdleInAddOn_HeadTwitch;
		constexpr uint32_t kLooksAround = 0x0010D130;
		g_config.screenGlitches = false;
		scene_.game.AddForm(engine::kIdlesWithRoll[0], idle_);
		scene_.SetIdle(&idle_);
		scene_.StartAnew();
		scene_.Run(kTwice);
		Check(AllRollsAreSeen(1) && !scene_.gameCracklesStopped && scene_.gameCracklesHeard && !scene_.OurCrackles(),
		      "a hit on the head: then what the game does is always seen and heard");

		g_config.hitRolls = false;
		scene_.RunStanding(kUntilAllIsOver);
		scene_.StartAnew();
		scene_.Run(kTwice);
		Check(scene_.events.empty() && scene_.gameCracklesStopped && !scene_.gameCracklesHeard,
		      "HitRolls=0: then it's neither seen nor heard");
		g_config.hitRolls = true;

		scene_.game.AddForm(kTwitchInAddOn, idle_);
		scene_.StartAnew();
		scene_.Run(kTwice);
		Check(scene_.RollsSeen(0) == scene_.RollsOfGame(0) && scene_.RollsSeen(0),
		      "also the twitching of the broken ones in Old World Blues, wherever that file stands in the load order");

		scene_.game.AddForm(kLooksAround, idle_);
		scene_.RunStanding(kUntilAllIsOver);
		scene_.StartAnew();
		scene_.Run(kTwice);
		Check(!scene_.RollsSeen(0) && scene_.gameCracklesStopped, "but not when he only looks around");
		scene_.SetIdle(nullptr);
	}

	// With all of them in the same beat, as robots are that have come into sight together.
	void GlitchesTest::ShowOriginal()
	{
		scene_.MoveInStep(true);
		g_config.screenGlitches = false;
		g_config.originalGlitches = true;
		scene_.StartAnew();
		scene_.Run(133);
		const std::vector<Event> ofFirst = scene_.EventsOf(0);
		int together = 0;
		for (const Event& event : scene_.events)
		{
			together += event.robot && std::any_of(ofFirst.begin(), ofFirst.end(), [&event](const Event& first) {
				return first.kind == event.kind && fabs(first.at - event.at) < 0.05;
			});
		}
		scene_.TellAll("OriginalGlitches=1, 133 s");
		Check(AllRollsAreSeen(19) && scene_.gameCracklesHeard > 90 && !scene_.gameCracklesStopped &&
		          !scene_.OurCrackles() && scene_.Count(GlitchScene::kLightDrop) > 50 && together > 100,
		      "OriginalGlitches=1: every roll, crackle and light drop of the game, all robots at once");
		UseUsualSettings();
		Check(!g_config.originalGlitches, "that's off by itself");
	}

	// ---------------------------------------------------------------- what belongs to the game

	bool GlitchesTest::HasOwnLight(int robot) const
	{
		return scene_.robots[robot].light.IsUntouched();
	}

	void GlitchesTest::GiveLightBack()
	{
		g_pictureRolls.Leave("test");
		scene_.RunStanding(9);
		scene_.Run(1);
		g_pictureRolls.Leave("test");
		bool isUntouched = true;
		for (int i = 0; i < GlitchScene::kRobots; ++i)
			isUntouched = isUntouched && HasOwnLight(i) && scene_.robots[i].material.Holders() == 1;
		Check(isUntouched, "a game is loaded: the light belongs to the game again");
	}

	// He dies: the light is given up at once, and nobody takes it before he lives again.
	void GlitchesTest::LeaveLightOfDeadAlone()
	{
		Actor& actor = scene_.robots[0].actor;
		scene_.Run(1);
		actor.SetLifeState(LifeState::kDying);
		insides::ReleaseLight(actor.Id());
		scene_.Run(1);
		const bool isReleased = HasOwnLight(0);
		scene_.StartAnew();
		scene_.Run(60);
		// what the game does with a dead one's screen is tested in death_screen_test.cpp; here: no glitch of ours
		const bool isCalm = scene_.RollsSeen(0) == scene_.RollsOfGame(0);
		actor.SetLifeState(LifeState::kAlive);
		insides::AllowLight(actor.Id());
		scene_.Run(1);
		Check(isReleased && isCalm && !HasOwnLight(0), "one who dies: his light is left alone until he lives again");
		scene_.MoveInStep(false);
		g_config.screenGlitches = false;
		scene_.RunStanding(9);
	}

	void GlitchesTest::LeaveOwnCracklesAlone()
	{
		scene_.StartAnew();
		insides::MarkSoundAsOurs(scene_.StartCrackle(0));
		scene_.RunStanding(1);
		Check(!scene_.gameCracklesStopped && scene_.gameCracklesHeard == 1,
		      "the crackle of a glitch of ours is left alone");
	}

	// One walks away in the middle of it, one is taken out of the game.
	void GlitchesTest::LoseRobots()
	{
		Robot& away = scene_.robots[0];
		Robot& gone = scene_.robots[1];
		Robot& third = scene_.robots[2];
		Robot& sharing = scene_.robots[3];
		away.actor.MoveTo(9000);
		scene_.game.actors.Replace(gone.actor, &somethingElse_);
		// the game has let go of its property: when the plugin does so too, nobody holds it any more
		engine::LetGo(&gone.picturePlace.Texturing());
		TakeFreedObjects();
		scene_.Run(1);
		Check(away.picturePlace.IsUntouched() && away.picturePlace.Texturing().Holders() == 1 &&
		          g_pictureRolls.Count() == 2,
		      "one that is far away has everything back");
		Check(TakeFreedObjects() == 1 && gone.picturePlace.IsUntouched() && HasOwnLight(1),
		      "one that is gone: its property is freed by us, as nobody else holds it any more");
		g_pictureRolls.Leave("test");
		Check(third.picturePlace.IsUntouched() && sharing.picturePlace.IsUntouched() &&
		          sharing.picturePlace.Texturing().Holders() == 2 && !g_pictureRolls.Count(),
		      "a game is loaded: all of them have everything back, also the two that share one");
	}

	void GlitchesTest::MeetOddRobots()
	{
		scene_.robots[0].actor.MoveTo(0);
		scene_.robots[0].picturePlace.RemovePlace();
		scene_.robots[2].picturePlace.RemoveControllers();
		scene_.robots[3].glass.SetTexturing(nullptr);
		scene_.robots[4].glass.SetTexturing(nullptr);
		for (int i = 0; i < 100; ++i)
		{
			AdvanceTime(0.1);
			g_pictureRolls.Frame(TimeNow());
			g_crackleWatcher.Frame(TimeNow());
		}
		Check(!g_pictureRolls.Count(), "screens that don't move, or have no such thing, are left alone");
	}
}

void TestGlitches()
{
	const auto test = std::make_unique<GlitchesTest>();  // too large for the stack
	test->Run();
}

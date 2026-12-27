// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See group_test.h. The steps follow each other in one scene: each begins where the last one ended.
#include "group_test.h"

#include "group_scene.h"
#include "shared/checks.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <string>

namespace
{
	using namespace made_up_game;

	constexpr double kClosed = 8;  // a mouth that waits is never this far open
	constexpr double kRed = 2;     // of the redness of a screen: at least that in an alert,
	constexpr double kGrey = 1.2;  // and at most that otherwise

	class GroupTest
	{
	public:
		GroupTest(const RobotKind& kind, const Voices& voices) : scene_(kind, voices), kind_(kind) {}

		void Run();

	private:
		void ComeNear();
		void Wait();
		void HearLinesOfOthers();
		void LetOneTalk();
		void LetSeveralTalk();
		void LetOneTalkWithoutObject();
		void AlertOne();
		void BeginFight();
		void WatchThemTurnRed();
		void ShoutInFight();
		void EndFight();
		void LetOneDie();
		void GiveOtherFace();
		void GiveAlertFace();
		void DestroyOne();
		void LoseTheOneThatTalks();
		void LoseModel();
		void LeaveAndReturn();
		void SwitchOnBothKinds();
		void LoadSave();

		void CheckMouths(bool isRight, const char* what);
		bool AreClosed(std::initializer_list<int> which) const;
		void CheckSirens(std::initializer_list<int> from, const char* what);
		bool IsUsualSiren(const RequestedSound& sound) const;
		bool AllHaveGamePictureAgain() const;

		static constexpr int kDestroyed = 5;  // the robot that is deleted in the middle of the test

		GroupScene scene_;
		const RobotKind& kind_;
		std::optional<GameTexture> alert_;
		uint32_t holdersBefore_ = 0;  // of the game's texture
		PlayingSound* talking_ = nullptr;
	};

	void GroupTest::Run()
	{
		g_config.reboot = false;  // the snow between two faces: see new_face_test.cpp
		ComeNear();
		Wait();
		HearLinesOfOthers();
		LetOneTalk();
		LetSeveralTalk();
		LetOneTalkWithoutObject();
		AlertOne();
		BeginFight();
		ShoutInFight();
		EndFight();
		LetOneDie();
		GiveOtherFace();
		DestroyOne();
		LoseTheOneThatTalks();
		LoseModel();
		LeaveAndReturn();
		SwitchOnBothKinds();
		LoadSave();
		scene_.frames.TellDurations();
	}

	// A check that looks at mouths. The pictures of the broken ones never hold still enough for that.
	void GroupTest::CheckMouths(bool isRight, const char* what)
	{
		if (!kind_.isBroken)
			Check(isRight, what);
	}

	bool GroupTest::AreClosed(std::initializer_list<int> which) const
	{
		return std::all_of(which.begin(), which.end(), [this](int i) { return scene_.mostOpen[i] < kClosed; });
	}

	void GroupTest::ComeNear()
	{
		holdersBefore_ = scene_.picture.Holders();
		scene_.WalkFarAway();
		scene_.Run(0.6);
		Check(scene_.HasGameTexture(0) && scene_.HasGameTexture(5), "130 m away: they keep the game's picture");
		scene_.StandAmongThem();
		scene_.Run(2.5);
		bool eachHasItsOwn = true;
		for (int i = 0; i < GroupScene::kRobots; ++i)
		{
			eachHasItsOwn = eachHasItsOwn && !scene_.HasGameTexture(i);
			for (int k = 0; k < i; ++k)
				eachHasItsOwn = eachHasItsOwn && scene_.TextureOf(i) != scene_.TextureOf(k);
		}
		Check(eachHasItsOwn, "near them: every one has a picture of its own");
		Check(scene_.StrangerHasGameTexture() && scene_.StrangerShowsGamePicture(),
		      "the soldier beside them isn't touched");
		Check(scene_.IsDrawnLive(0) && scene_.HasFinishedDrawing(1),
		      "the nearest one is drawn live, the others share finished drawings");
		Check(scene_.robots[3].shader.IsMarkedAsChanged(), "the game is told that the picture has changed");
		Check(scene_.picture.Holders() == holdersBefore_, "the game's picture is still held as often as before");
	}

	void GroupTest::Wait()
	{
		scene_.RememberWaiting(1);
		scene_.ForgetChanges();
		scene_.Run(9);
		int moving = 0;
		std::string counts;
		for (int i = 0; i < GroupScene::kRobots; ++i)
		{
			moving += i > 0 && scene_.changes[i] >= 3;
			counts += " " + std::to_string(scene_.changes[i]);
		}
		Tell("changes of picture in 9 s:%s; at most %d at once", counts.c_str(), scene_.mostChangesAtOnce);
		Check(moving >= GroupScene::kRobots - 3 && (scene_.mostChangesAtOnce <= 4 || kind_.isBroken),
		      "they blink and look around, each in its own time");
		CheckMouths(AreClosed({0, 3}), "and nobody opens his mouth");
	}

	void GroupTest::HearLinesOfOthers()
	{
		PlayingSound* voice = scene_.Say(scene_.voices.somebodyElses, 2);
		scene_.Run(1.5);
		scene_.EndVoice(voice);
		CheckMouths(AreClosed({2, 0}), "a line that isn't his, from one of them: nobody moves his mouth");
		voice = scene_.Say(scene_.voices.line, GroupScene::kStranger);
		scene_.Run(1.5);
		scene_.EndVoice(voice);
		CheckMouths(AreClosed({0, 1, 2, 3, 4, 5}), "a line of theirs, but the soldier says it: nobody moves his mouth");
	}

	void GroupTest::LetOneTalk()
	{
		PlayingSound* voice = scene_.Say(scene_.voices.line, 3, VoiceState::kListed);
		scene_.Run(0.4);
		const bool waitedForVoice = AreClosed({3});
		voice->SetState(VoiceState::kHeard);
		scene_.Run(scene_.voices.lineSeconds);
		scene_.EndVoice(voice);
		std::string openings;
		for (double opening : scene_.mostOpen)
			openings += " " + std::to_string(lround(opening));
		Tell("mouths open at most:%s", openings.c_str());
		CheckMouths(waitedForVoice && scene_.mostOpen[3] > 14 && AreClosed({0, 1, 2, 4}),
		            "the fourth one talks: only he opens his mouth");
		scene_.Run(1.2);
		scene_.Run(0.4);
		CheckMouths(AreClosed({3}), "and closes it after the line");
		scene_.Run(3.5);
		Check(scene_.HasFinishedDrawing(3), "then he is one of the others again");
	}

	void GroupTest::LetSeveralTalk()
	{
		PlayingSound* first = scene_.Say(scene_.voices.line, 1);
		PlayingSound* second = scene_.Say(scene_.voices.anotherLine, 4);
		scene_.Run(1.6);
		CheckMouths(scene_.mostOpen[1] > 12 && scene_.mostOpen[4] > 12 && AreClosed({0, 2, 3}),
		            "two talk at once: both move their mouths");
		PlayingSound* third = scene_.Say(scene_.voices.line, 2);
		PlayingSound* fourth = scene_.Say(scene_.voices.anotherLine, 5);
		scene_.Run(1);
		for (PlayingSound** voice : {&first, &second, &third, &fourth})
			scene_.EndVoice(*voice);
		scene_.Run(4);
		CheckMouths(scene_.mostOpen[5] < 9, "four at once: no trouble, the fourth stays quiet");
	}

	void GroupTest::LetOneTalkWithoutObject()
	{
		constexpr float kBeside = 20;
		PlayingSound* voice = scene_.Say(scene_.voices.line, GroupScene::kNobody);
		voice->MoveTo(scene_.robots[2].actor.East() + kBeside, kBeside, kBeside);
		scene_.Run(1.6);
		scene_.EndVoice(voice);
		CheckMouths(scene_.mostOpen[2] > 12 && AreClosed({1, 3}),
		            "a voice without a 3D object: the robot at that place talks");
		scene_.Run(3);
	}

	// The siren that is usual, as loud as the game's own.
	bool GroupTest::IsUsualSiren(const RequestedSound& sound) const
	{
		return sound.isPlayed && sound.flags == engine::kSoundFlags_InTheWorld && sound.reach > 1000 &&
		       sound.up == 90 && sound.file == "fx\\npc\\robotsecuritron\\siren\\npc_securitron_siren_06.wav";
	}

	// Each of these has chirped once since the last time, one after the other, and nobody else.
	void GroupTest::CheckSirens(std::initializer_list<int> from, const char* what)
	{
		const std::vector<RequestedSound>& sounds = scene_.game.audio.requested;
		bool isRight = sounds.size() == from.size();
		for (int robot : from)
		{
			const void* root = &scene_.robots[robot].root;
			isRight = isRight && 1 == std::count_if(sounds.begin(), sounds.end(), [root](const RequestedSound& sound) {
				return sound.source == root;
			});
		}
		double before = -1;
		for (const RequestedSound& sound : sounds)
		{
			Tell("siren at %.2f s: %s, flags %X, %.1f dB quieter, heard up to %.0f, %.0f up", sound.at,
			     sound.file.c_str(), sound.flags, sound.quieterDecibels, sound.reach, sound.up);
			isRight = isRight && IsUsualSiren(sound) && sound.at - before > 0.3;
			before = sound.at;
		}
		scene_.game.audio.requested.clear();
		Check(isRight, what);
	}

	void GroupTest::AlertOne()
	{
		CheckSirens({}, "until now no siren was heard");
		scene_.SetAlerted({1}, true);
		scene_.Run(3);
		if (kind_.hasSiren)
			CheckSirens({1}, "one of them is alerted: only his siren chirps, once");
		else
			CheckSirens({}, "one of them is alerted: these have no siren");
	}

	void GroupTest::BeginFight()
	{
		scene_.SetFighting({0, 2, 3}, true);
		WatchThemTurnRed();
		Tell("red/green: %.1f %.1f %.1f %.1f %.1f", scene_.RednessOf(0), scene_.RednessOf(1), scene_.RednessOf(2),
		     scene_.RednessOf(3), scene_.RednessOf(4));
		Check(scene_.RednessOf(0) > kRed && scene_.RednessOf(2) > kRed && scene_.RednessOf(3) > kRed &&
		          scene_.RednessOf(1) < kGrey && scene_.RednessOf(4) < kGrey,
		      "three of them fight: only their screens are red");
		if (kind_.hasSiren)
			CheckSirens({0, 2, 3}, "and their sirens chirp, one after the other");
		else
			CheckSirens({}, "and still no siren");
	}

	void GroupTest::WatchThemTurnRed()
	{
		constexpr int kFighters[] = {0, 2, 3};
		double turnedAt[3] = {};
		for (double seconds = 0; seconds < 3; seconds += 0.04)
		{
			scene_.Run(0.04);
			for (int i = 0; i < 3; ++i)
			{
				if (!turnedAt[i] && scene_.RednessOf(kFighters[i]) > kRed)
					turnedAt[i] = seconds;
			}
		}
		const auto [soonest, latest] = std::minmax({turnedAt[0], turnedAt[1], turnedAt[2]});
		Tell("they are red after %.2f, %.2f and %.2f s", turnedAt[0], turnedAt[1], turnedAt[2]);
		Check(kind_.isBroken ||
		          (soonest > 0 && latest - soonest > 0.06 && fabs(turnedAt[1] - turnedAt[2]) > 0.03),
		      "a fight begins for three of them at once: they turn red one after the other");
	}

	void GroupTest::ShoutInFight()
	{
		scene_.RememberWaiting(2, true);
		PlayingSound* voice = scene_.Say(scene_.voices.line, 2);
		scene_.Run(1.6);
		scene_.EndVoice(voice);
		CheckMouths(scene_.mostOpen[2] > 10 && scene_.RednessOf(2) > kRed, "one of them shouts, on his red screen");
	}

	void GroupTest::EndFight()
	{
		scene_.SetFighting({0, 2, 3}, false);
		scene_.Run(4.4);
		Check(scene_.RednessOf(0) < kGrey && scene_.RednessOf(2) < kGrey && scene_.RednessOf(3) < kGrey,
		      "the fight is over: grey again");
		scene_.SetAlerted({1}, false);
		scene_.Run(0.6);
		CheckSirens({}, "and no siren when it ends");
	}

	// Whether a picture is that of a screen that is off: dark in the middle; only the unused byte of a point is full.
	bool IsDark(const Picture& picture)
	{
		const std::vector<uint8_t>& points = picture.points;
		const uint8_t* middle = picture.At(picture.width / 2, picture.height / 2);
		return *std::max_element(points.begin(), points.end() - 1) == 255 && middle[kBlue] < 20;
	}

	void GroupTest::LetOneDie()
	{
		scene_.robots[4].actor.SetLifeState(LifeState::kDead);
		scene_.Run(2.2);
		scene_.ForgetChanges();
		const IDirect3DTexture9* dark = scene_.Shown(4);
		scene_.Run(4);
		if (dark == scene_.Shown(5))
		{
			Tell("(the one beside him blinks just now)");
			scene_.Run(0.4);
		}
		const bool differs = dark != scene_.Shown(5);
		Tell("the dead one: %d changes; the one beside him shows %s picture", scene_.changes[4],
		     differs ? "another" : "the same");
		scene_.LookAt(4);
		Check(scene_.changes[4] == 0 && differs && IsDark(scene_.seen),
		      "a dead one's screen is dark and stays like that");
		scene_.robots[4].actor.SetLifeState(LifeState::kAlive);
		scene_.Run(1.2);
	}

	void GroupTest::GiveOtherFace()
	{
		scene_.GiveOtherFace(4);
		scene_.Run(0.6);
		Check(scene_.TextureOf(4) == &scene_.otherPicture && scene_.Shown(4) == scene_.otherPicture.Original() &&
		          scene_.picture.Holders() == holdersBefore_ - 1,
		      "a script gives one of them another face: we let go of him");
		if (kind_.alertPicture)
			GiveAlertFace();
		scene_.GiveOwnFace(4);
		scene_.Run(0.6);
		Check(!scene_.HasGameTexture(4), "and he's one of them again when he gets his face back");
	}

	void GroupTest::GiveAlertFace()
	{
		alert_.emplace(scene_.graphics, kind_.alertPicture);
		scene_.robots[4].shader.SetTexture(*alert_);
		const uint32_t holders = alert_->Holders();
		scene_.Run(3.5);
		Tell("red/green: %.1f, the others %.1f %.1f", scene_.RednessOf(4), scene_.RednessOf(3), scene_.RednessOf(0));
		Check(scene_.TextureOf(4) != &*alert_ && scene_.RednessOf(4) > kRed && scene_.RednessOf(3) < kGrey,
		      "a script gives him the red face: he's ours, and red without a fight");
		Check(alert_->Holders() == holders, "the game's red picture is still held as often as before");
	}

	// From here on nobody may look at that robot any more, so the frames are unseen.
	void GroupTest::DestroyOne()
	{
		Robot& robot = scene_.robots[kDestroyed];
		robot.DestroyModel();
		scene_.game.actors.Replace(robot.actor);
		scene_.game.forms.Remove(robot.actor.Id());
		talking_ = scene_.Say(scene_.voices.line, 3);
		scene_.RunUnseen(0.6);
		Check(scene_.picture.Holders() == holdersBefore_ - 1,
		      "one is destroyed: nothing of his is touched, and nothing is left behind");
	}

	void GroupTest::LoseTheOneThatTalks()
	{
		Robot& robot = scene_.robots[3];
		scene_.game.actors.Replace(robot.actor);
		scene_.RunUnseen(0.6);
		Check(scene_.HasGameTexture(3),
		      "one that is talking isn't among the actors any more: he has the game's picture back");
		scene_.EndVoice(talking_);
		scene_.game.actors.FillGap(robot.actor);
	}

	void GroupTest::LoseModel()
	{
		const NiObject* texture = scene_.TextureOf(1);
		scene_.robots[1].LoseModel();
		scene_.RunUnseen(0.6);
		Check(scene_.TextureOf(1) == texture && scene_.Shown(1) == scene_.picture.Original(),
		      "one whose 3D is out of reach shows the game's picture, not something that is deleted");
		scene_.robots[1].FindModel();
		scene_.RunUnseen(0.6);
	}

	bool GroupTest::AllHaveGamePictureAgain() const
	{
		for (int i = 0; i < GroupScene::kRobots; ++i)
		{
			if (i != kDestroyed && !scene_.ShowsGamePicture(i))
				return false;
		}
		return true;
	}

	void GroupTest::LeaveAndReturn()
	{
		scene_.WalkFarAway();
		scene_.RunUnseen(4);
		const ULONG holdersOfOriginal = scene_.picture.HoldersOfOriginal();
		Tell("the game's picture is held %u times (%u before, one robot is gone), its texture %lu time(s)",
		     scene_.picture.Holders(), holdersBefore_, holdersOfOriginal);
		Check(AllHaveGamePictureAgain() && holdersOfOriginal == 1,
		      "far away again: they all have the game's picture back");
		scene_.StandAmongThem();
		scene_.RunUnseen(1.9);
		Check(!scene_.HasGameTexture(0) && !scene_.HasGameTexture(6), "back again: live again");
	}

	void GroupTest::SwitchOnBothKinds()
	{
		constexpr int kStranger = GroupScene::kStranger;
		g_config.*kind_.isOn = true;
		g_config.*kind_.areOthersOn = true;
		scene_.RunUnseen(3.1);
		Check(!scene_.StrangerHasGameTexture() && !scene_.StrangerShowsGamePicture() && !scene_.HasGameTexture(0) &&
		          scene_.TextureOf(0) != scene_.TextureOf(kStranger),
		      "both kinds at once: each has its own face");
		PlayingSound* voice = scene_.Say(scene_.voices.line, kStranger);
		scene_.RunUnseen(1.1);
		if (kind_.alertPicture)  // these two kinds have the same lines
			Check(scene_.IsDrawnLive(kStranger), "the one of the other kind talks: he's drawn live");
		scene_.EndVoice(voice);
	}

	void GroupTest::LoadSave()
	{
		AnnounceLoading();
		Check(AllHaveGamePictureAgain() && scene_.picture.Holders() == holdersBefore_ - 1,
		      "loading a save: everything is as it was");
		Check(scene_.StrangerHasGameTexture() || scene_.StrangerShowsGamePicture(),
		      "and the other kind has its picture back too");
		Check(TakeFreedObjects() == 0, "and the game never threw its picture away");
	}
}

void TestGroup(const RobotKind& kind, const Voices& voices)
{
	const auto test = std::make_unique<GroupTest>(kind, voices);  // too large for the stack
	test->Run();
}

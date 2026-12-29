// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See solo_face_test.h. The steps follow each other in one scene: each begins where the last one ended.
#include "solo_face_test.h"

#include "screen_presence.h"
#include "seen_colour.h"
#include "settings/config.h"
#include "shared/checks.h"
#include "shared/texture_number.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>

namespace
{
	using namespace made_up_game;

	constexpr double kClosed = 8;  // a mouth that waits is never this far open
	constexpr double kRed = 2;     // of the redness of a screen: at least that in an alert,
	constexpr double kGrey = 1.2;  // and at most that otherwise

	class SoloFaceTest
	{
	public:
		SoloFaceTest(const SoloRobot& who, const Voices& voices) :
			scene_(who, voices), wideOpen_(who.IsBigScreen() ? 5 : 12)  // the big screen is dark: less changes there
		{
		}

		void Run();

	private:
		void ComeNear();
		void HearSomebodyElse();
		void SayLine();
		void SayAnotherLine();
		void PauseInLine();
		void PauseBeforeLine();
		void ChangeColour();
		void SetColour(SeenColour colour);

		void StayGreenInFight();
		void TurnRed();
		void TalkInFight();
		void EndFight();
		void DieInFight();
		void IgnoreWhatIsNoCreature();
		void SwitchOffRedAlert();
		void MeetInFight();

		void LetGameLoadPictureAgain();
		void LeaveAndReturn();
		void LoadSave();

		void CompareAfterPause(const std::vector<double>& straight, const std::vector<double>& paused) const;

		SoloFaceScene scene_;
		const double wideOpen_;
	};

	void SoloFaceTest::Run()
	{
		ComeNear();
		HearSomebodyElse();
		SayLine();
		SayAnotherLine();
		PauseInLine();
		PauseBeforeLine();
		ChangeColour();
		if (scene_.who.IsBigScreen())
			StayGreenInFight();
		else
		{
			TurnRed();
			TalkInFight();
			EndFight();
			DieInFight();
			IgnoreWhatIsNoCreature();
			SwitchOffRedAlert();
			MeetInFight();
			LetGameLoadPictureAgain();
		}
		LeaveAndReturn();
		LoadSave();
		scene_.EndFilm();
		scene_.frames.TellDurations();
	}

	// ---------------------------------------------------------------- talking

	void SoloFaceTest::ComeNear()
	{
		scene_.WalkAway();
		scene_.Run(0.6);
		Check(scene_.picture.ShowsOriginal(), "130 m away: his own picture stays, nothing is loaded");
		scene_.ComeNear();
		scene_.Run(1);
		if (scene_.who.besideId)
			Check(!scene_.picture.ShowsOriginal() && !scene_.beside.ShowsOriginal() &&
			          scene_.picture.Shown() != scene_.beside.Shown(),
			      "near her: she and Victor beside her are both drawn live");
		else
			Check(!scene_.picture.ShowsOriginal() && scene_.beside.ShowsOriginal(),
			      "near him: his screen is drawn live, the other robot's isn't touched");
		Check(scene_.picture.Shown()->GetLevelCount() == static_cast<DWORD>(scene_.who.levels),
		      "with all the smaller copies for a distance");
		scene_.RememberWaiting();
		scene_.Run(5);
		Check(scene_.mostOpen < kClosed, "nobody talks: his mouth stays closed");
	}

	void SoloFaceTest::HearSomebodyElse()
	{
		PlayingSound* voice = scene_.Say(scene_.voices.somebodyElses, VoiceState::kListed);
		scene_.Run(0.3);
		voice->SetState(VoiceState::kHeard);
		scene_.Run(2);
		scene_.EndVoice(voice);
		Check(scene_.mostOpen < kClosed, "another robot talks with his voice folder: his mouth stays closed");
	}

	void SoloFaceTest::SayLine()
	{
		PlayingSound* voice = scene_.Say(scene_.voices.line, VoiceState::kListed);
		scene_.Run(0.5);
		Check(scene_.mostOpen < kClosed, "his line is listed but can't be heard yet: he waits");
		voice->SetState(VoiceState::kHeard);
		const double heardAt = TimeNow();
		scene_.ForgetOpening();
		scene_.Run(scene_.voices.lineSeconds);
		scene_.EndVoice(voice);
		Tell("his mouth is open %.2f s after his voice is heard, at most %.0f", scene_.firstOpenAt - heardAt,
		     scene_.mostOpen);
		Check(scene_.mostOpen > wideOpen_ * 1.25 && scene_.firstOpenAt >= 0, "he says his line");
		scene_.Run(1.2);
		scene_.Run(0.5);
		Check(scene_.mostOpen < kClosed, "and closes his mouth after it");
	}

	void SoloFaceTest::SayAnotherLine()
	{
		PlayingSound* voice = scene_.Say(scene_.voices.anotherLine);
		scene_.Run(1.5);
		Check(scene_.mostOpen > wideOpen_, "another line, without a wait");
		scene_.EndVoice(voice);
		scene_.Run(0.14);  // the drawing that is due next
		scene_.Run(1.5);
		Tell("after he is cut off his mouth is at most %.1f from closed", scene_.mostOpen);
		Check(scene_.mostOpen < kClosed, "cut off: he stops at once");
	}

	void SoloFaceTest::PauseInLine()
	{
		// once without a pause, to compare
		PlayingSound* voice = scene_.Say(scene_.voices.line);
		scene_.openings.clear();
		scene_.Run(3);
		const std::vector<double> straight = scene_.openings;
		scene_.EndVoice(voice);
		scene_.Run(1.6);

		voice = scene_.Say(scene_.voices.line);
		scene_.openings.clear();
		scene_.Run(1.1);
		std::vector<double> paused = scene_.openings;
		voice->SetState(VoiceState::kPaused);
		scene_.Run(0.2);
		const Picture standing = scene_.seen;
		scene_.Run(1.8);
		Check(standing == scene_.seen, "the game is paused in the middle of his line: his face stands still");
		voice->SetState(VoiceState::kHeard);
		scene_.openings.clear();
		scene_.Run(1.9);
		paused.insert(paused.end(), scene_.openings.begin(), scene_.openings.end());
		scene_.EndVoice(voice);
		CompareAfterPause(straight, paused);
		scene_.Run(1.6);
	}

	// How far the mouth was open in every frame of the same line, without a pause and with one that has been cut out:
	// how many frames later is it the same after the pause?
	void SoloFaceTest::CompareAfterPause(const std::vector<double>& straight, const std::vector<double>& paused) const
	{
		constexpr int kFurthest = 15;  // frames
		constexpr size_t kFirst = 65;  // the first ones after the pause
		constexpr size_t kMargin = 20;
		int shift = 0;
		double smallest = 1e9;
		double withoutShift = 0;
		for (int moved = -kFurthest; moved <= kFurthest; ++moved)
		{
			double sum = 0;
			int count = 0;
			for (size_t i = kFirst; i + kMargin < straight.size() && i + kMargin < paused.size(); ++i)
			{
				sum += fabs(paused[i + moved] - straight[i]);
				++count;
			}
			const double difference = sum / count;
			if (moved == 0)
				withoutShift = difference;
			if (difference < smallest)
			{
				smallest = difference;
				shift = moved;
			}
		}
		Tell("after the pause his mouth is %.0f ms late (difference %.1f, best %.1f)", shift * Frames::kSeconds * 1000,
		     withoutShift, smallest);
		Check(abs(shift) <= 2 && withoutShift < 4, "after it his lips are where they'd be without the pause");
	}

	void SoloFaceTest::PauseBeforeLine()
	{
		PlayingSound* voice = scene_.Say(scene_.voices.line, VoiceState::kListed);
		scene_.game.SetConsoleOpen(true);
		scene_.Run(4);
		Check(scene_.mostOpen < kClosed, "paused before his voice starts: he waits for it");
		scene_.game.SetConsoleOpen(false);
		scene_.Run(0.2);
		voice->SetState(VoiceState::kHeard);
		scene_.Run(1.5);
		Check(scene_.mostOpen > wideOpen_, "and then says his line");
		scene_.EndVoice(voice);
		scene_.Run(1.6);
	}

	// ---------------------------------------------------------------- the colour of the screen

	void SoloFaceTest::SetColour(SeenColour colour)
	{
		Choose(g_config.*scene_.who.colour, colour);
		for (SoloFace* face : {&g_victor, &g_jane, &g_marilyn, &g_yesMan, &g_yesManScreen})
			face->Changed(L"a colour");
		scene_.Run(1.5);
	}

	void SoloFaceTest::ChangeColour()
	{
		// in the game the big screen is green
		const SeenColour usual = scene_.who.IsBigScreen() ? SeenColour::kGreen : SeenColour::kGrey;
		bool isRight = IsInColour(scene_.seen, usual);
		for (SeenColour colour : {SeenColour::kAmber, SeenColour::kGreen, SeenColour::kViolet, SeenColour::kBlue})
		{
			SetColour(colour);
			isRight = isRight && !scene_.picture.ShowsOriginal() && IsInColour(scene_.seen, colour);
		}
		Check(isRight, "his screen gets every colour of the menu at once");
		if (!scene_.who.IsBigScreen())
		{
			scene_.robot.SetFighting(true);
			scene_.Run(1.5);
			const bool isRed = scene_.RednessNow() > kRed;
			scene_.robot.SetFighting(false);
			scene_.Run(4);
			Check(isRed && IsInColour(scene_.seen, SeenColour::kBlue), "a blue one turns red in a fight, and blue after it");
		}
		SetColour(SeenColour::kGrey);
		Check(IsInColour(scene_.seen, usual), "and it gets its usual colour back");
	}

	// ---------------------------------------------------------------- fighting

	void SoloFaceTest::StayGreenInFight()
	{
		scene_.robot.SetFighting(true);
		scene_.Run(1.5);
		Check(scene_.RednessNow() < 1, "the big screen stays green, whatever happens");
		scene_.robot.SetFighting(false);
	}

	void SoloFaceTest::TurnRed()
	{
		const double calm = scene_.RednessNow();
		scene_.robot.SetFighting(true);
		scene_.Run(0.1);
		double least = 99;
		double most = 0;
		for (int frame = 0; frame < 25; ++frame)
		{
			scene_.Run(Frames::kSeconds);
			least = (std::min)(least, scene_.RednessNow());
			most = (std::max)(most, scene_.RednessNow());
		}
		scene_.Run(0.4);
		const double alert = scene_.RednessNow();
		Tell("red/green: calm %.2f, on the way %.2f to %.2f, in a fight %.2f", calm, least, most, alert);
		Check(calm < kGrey && alert > kRed, "in a fight: the screen is red");
		Check(least < 0.8 * alert, "and gets there through a torn picture");
	}

	void SoloFaceTest::TalkInFight()
	{
		scene_.Run(1.5);
		if (scene_.who.faceFile)
			scene_.Run(1);
		scene_.RememberOnlyThis();
		scene_.Run(3);
		Check((scene_.mostOpen < kClosed || scene_.who.faceFile) && scene_.RednessNow() > kRed,
		      "between his lines: red, mouth closed");
		PlayingSound* voice = scene_.Say(scene_.voices.line);
		scene_.Run(scene_.voices.lineSeconds);
		scene_.EndVoice(voice);
		Check(scene_.mostOpen > 12 && scene_.RednessNow() > kRed, "he talks on the red screen too");
	}

	void SoloFaceTest::EndFight()
	{
		scene_.robot.SetFighting(false);
		scene_.Run(1);
		Check(scene_.RednessNow() > kRed, "out of the fight for 1 s: still red");
		scene_.robot.SetFighting(true);
		scene_.Run(2);
		scene_.robot.SetFighting(false);
		scene_.Run(1.5);
		Check(scene_.RednessNow() > kRed, "and it doesn't go to and fro when the fight goes on");
		scene_.Run(2.5);
		Check(scene_.RednessNow() < kGrey, "the fight is over: grey again");
	}

	void SoloFaceTest::DieInFight()
	{
		scene_.robot.SetFighting(true);
		scene_.Run(1);
		scene_.robot.SetLifeState(LifeState::kDead);
		scene_.robot.SetFighting(false);
		scene_.Run(4);
		Check(scene_.RednessNow() > kRed, "he is shot in the fight: his screen stays as it was");
		scene_.robot.SetLifeState(LifeState::kAlive);
		scene_.Run(3.5);
	}

	void SoloFaceTest::IgnoreWhatIsNoCreature()
	{
		scene_.robot.SetType(engine::kFormType_Reference);
		scene_.robot.SetFighting(true);
		scene_.Run(0.6);
		Check(scene_.RednessNow() < kGrey, "something that isn't a creature is never asked");
		scene_.robot.SetType(engine::kFormType_Creature);
	}

	void SoloFaceTest::SwitchOffRedAlert()
	{
		g_config.redAlert = false;
		scene_.Run(0.6);
		Check(scene_.RednessNow() < kGrey, "RedAlert=0: grey in a fight too");
		g_config.redAlert = true;
	}

	void SoloFaceTest::MeetInFight()
	{
		constexpr int kMostFrames = 60;
		scene_.WalkAway();
		scene_.Run(3.4);
		scene_.ComeNear();
		scene_.Run(0.3);
		for (int frame = 0; frame < kMostFrames && scene_.picture.ShowsOriginal(); ++frame)
			scene_.Run(Frames::kSeconds);
		scene_.Run(0.04);
		Check(!scene_.picture.ShowsOriginal() && scene_.RednessNow() > kRed,
		      "met in the middle of a fight: red from the first picture on");
		scene_.robot.SetFighting(false);
		scene_.Run(3.5);
		Check(scene_.RednessNow() < kGrey, "and grey after it");
	}

	// ---------------------------------------------------------------- the game's own picture

	void SoloFaceTest::LetGameLoadPictureAgain()
	{
		const int ours = NumberOf(scene_.picture.Shown());
		scene_.picture.LoadAgain();
		scene_.Run(0.3);
		Check(NumberOf(scene_.picture.Shown()) == ours, "the game loads his picture again: ours is back");
		scene_.WalkAway();
		scene_.Run(2);
		Check(NumberOf(scene_.picture.Shown()) == ours, "just gone: not yet given up");
		scene_.Run(1.6);
		Check(scene_.picture.ShowsOriginal(), "gone for 3 s: the game's own picture is back");
		Check(scene_.picture.HoldersOfOriginal() == 1, "and nobody else holds it");
	}

	void SoloFaceTest::LeaveAndReturn()
	{
		if (scene_.who.IsBigScreen())
		{
			scene_.WalkAway();
			scene_.Run(3.8);
			Check(scene_.picture.ShowsOriginal(), "gone for 3 s: the game's own picture is back");
		}
		scene_.ComeNear();
		scene_.Run(1.2);
		if (!scene_.who.IsBigScreen())
			Check(!scene_.picture.ShowsOriginal(), "back again: live again");
	}

	void SoloFaceTest::LoadSave()
	{
		AnnounceLoading();
		Check(scene_.picture.ShowsOriginal() && scene_.beside.ShowsOriginal(),
		      "loading a save: the game's own picture is back");
	}
}

void TestSoloFace(const SoloRobot& who, const Voices& voices)
{
	const auto test = std::make_unique<SoloFaceTest>(who, voices);
	test->Run();
}

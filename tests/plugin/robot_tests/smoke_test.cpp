// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See smoke_test.h.
#include "smoke_test.h"

#include "face_artist.h"
#include "faces/face_limits.h"
#include "group_scene.h"
#include "shared/checks.h"
#include "shared/film.h"
#include "shared/stopwatch.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <utility>
#include <vector>

namespace
{
	using namespace made_up_game;

	constexpr int kPoints = kSeenSize * kSeenSize;

	// How light the picture is at every place where smoke can be.
	using Smoke = std::vector<uint8_t>;

	// By how much the smoke differs on average.
	double Difference(const Smoke& a, const Smoke& b)
	{
		if (a.empty() || a.size() != b.size())
			return 1e9;
		double sum = 0;
		for (size_t i = 0; i < a.size(); ++i)
			sum += abs(a[i] - b[i]);
		return sum / a.size();
	}

	// What was seen of the smoke of several robots during some time.
	struct SmokeOfMany
	{
		double least = 1e9;       // how much of it that robot has that has the least
		double leastMoving = 1e9;
		double mostAlike = 1e9;   // how much those two differ that are most alike
	};

	class SmokeTest
	{
	public:
		SmokeTest(const RobotKind& kind, const Voices& voices) : scene_(kind, voices), artist_(kind.faceFile)
		{
			g_config.reboot = false;
			usual_.expression.mouth = kind.waitsWithOtherMouths ? 0 : static_cast<int>(face::kGrim);
		}

		void Run()
		{
			FindPlacesOfSmoke();
			WatchAll();
			LetOneTalk();
			WatchInFight();
			GoAway();
			scene_.frames.TellDurations();
		}

	private:
		void FindPlacesOfSmoke();
		void WatchAll();
		void LetOneTalk();
		void WatchInFight();
		void GoAway();

		std::vector<int> CountSmokeAtPoints();
		Smoke SmokeIn(const Picture& picture) const;
		Smoke SmokeOf(int robot) { return scene_.LookAt(robot) ? SmokeIn(scene_.seen) : Smoke(); }
		SmokeOfMany Watch(double seconds);
		void SaveAll(const std::string& file);

		GroupScene scene_;
		FaceArtist artist_;
		face::Pose usual_;          // how such a robot looks most of the time, without smoke
		std::vector<int> places_;   // the points where smoke can be
		Smoke without_;             // how light they are without it
	};

	// How often each point of a picture has smoke in the loop that the robots share.
	std::vector<int> SmokeTest::CountSmokeAtPoints()
	{
		constexpr int kSeen = 40;  // so much of the background it has to cover, of 255
		std::vector<int> often(kPoints);
		double least = 1e9;
		double most = 0;
		const Stopwatch duration;
		for (int step = 0; step < face::kSmokeLoopSteps; ++step)
		{
			face::Pose pose = usual_;
			face::SmokePuff puff;
			artist_.Drawing().HoldStill(pose, step * face::kStepSeconds);
			artist_.Drawing().DrawPuff(pose, puff);
			double all = 0;
			for (int y = 0; y < puff.height; ++y)
			{
				for (int x = 0; x < puff.width; ++x)
				{
					const uint8_t cover = puff.points[(static_cast<size_t>(y) * puff.width + x) * 2 + 1];
					often[static_cast<size_t>(puff.y + y) * kSeenSize + puff.x + x] += cover > kSeen;
					all += cover;
				}
			}
			least = (std::min)(least, all);
			most = (std::max)(most, all);
		}
		Tell("the loop: %d puffs, drawn in %.0f ms; the thinnest has %.0f %% of the thickest", face::kSmokeLoopSteps,
		     duration.Milliseconds(), least / most * 100);
		return often;
	}

	void SmokeTest::FindPlacesOfSmoke()
	{
		const std::vector<int> often = CountSmokeAtPoints();
		for (int i = 0; i < kPoints; ++i)
		{
			if (often[i] > face::kSmokeLoopSteps / 12)
				places_.push_back(i);
		}
		Tell("smoke is seen in %zu places", places_.size());
		without_ = SmokeIn(artist_.Draw(usual_));
	}

	Smoke SmokeTest::SmokeIn(const Picture& picture) const
	{
		Smoke smoke;
		for (int place : places_)
			smoke.push_back(picture.points[place * kPointBytes + kRed]);
		return smoke;
	}

	SmokeOfMany SmokeTest::Watch(double seconds)
	{
		constexpr int kRobots = GroupScene::kRobots;
		constexpr double kStep = 2 * face::kStepSeconds;
		std::vector<Smoke> before(kRobots);
		std::vector<double> amount(kRobots);
		std::vector<double> movement(kRobots);
		SmokeOfMany seen;
		int looks = 0;
		for (double passed = 0; passed < seconds; passed += kStep)
		{
			scene_.Run(kStep);
			std::vector<Smoke> now;
			for (int i = 0; i < kRobots; ++i)
			{
				now.push_back(SmokeOf(i));
				amount[i] += Difference(now[i], without_);
				if (looks > 0)
					movement[i] += Difference(now[i], before[i]);
				for (int k = 0; k < i; ++k)
					seen.mostAlike = (std::min)(seen.mostAlike, Difference(now[i], now[k]));
			}
			before.swap(now);
			++looks;
		}
		std::string numbers;
		for (int i = 0; i < kRobots; ++i)
		{
			const double itsAmount = amount[i] / looks;
			const double itsMovement = movement[i] / (looks - 1);
			seen.least = (std::min)(seen.least, itsAmount);
			seen.leastMoving = (std::min)(seen.leastMoving, itsMovement);
			char text[40];
			sprintf_s(text, " %.1f/%.1f", itsAmount, itsMovement);
			numbers += text;
		}
		Tell("smoke / movement:%s; the two most alike differ by %.1f", numbers.c_str(), seen.mostAlike);
		return seen;
	}

	void SmokeTest::SaveAll(const std::string& file)
	{
		Picture all(3 * kSeenSize, 3 * kSeenSize);
		for (int i = 0; i < GroupScene::kRobots; ++i)
		{
			if (scene_.LookAt(i))
				Paste(scene_.seen, all, i % 3 * kSeenSize, i / 3 * kSeenSize);
		}
		SavePicture(file, all, FilmLook::kAsInTheGame);
	}

	void SmokeTest::WatchAll()
	{
		scene_.StandAmongThem();
		scene_.Run(2.5);
		const SmokeOfMany smoke = Watch(8);
		SaveAll("all_calm.png");
		Check(smoke.least > 3, "all of them have smoke");
		Check(smoke.leastMoving > 0.8, "and it moves");
		Check(smoke.mostAlike > 1.5, "never two of them alike");
		Check(scene_.IsDrawnLive(0) && scene_.HasFinishedDrawing(1), "only the nearest one is drawn live");
	}

	// One that talks is drawn live, and then he isn't any more. His smoke goes on where it was.
	void SmokeTest::LetOneTalk()
	{
		constexpr int kTalker = 3;
		const double lineSeconds = scene_.voices.lineSeconds;
		PlayingSound* voice = scene_.Say(scene_.voices.line, kTalker);
		double largestAtSwitch = 0;
		double sumOfOthers = 0;
		int switches = 0;
		int others = 0;
		Smoke before = SmokeOf(kTalker);
		bool wasLive = scene_.IsDrawnLive(kTalker);
		for (double passed = 0; passed < lineSeconds + 5; passed += face::kStepSeconds)
		{
			scene_.Run(face::kStepSeconds);
			if (passed > lineSeconds)
				scene_.EndVoice(voice);
			const bool isLive = scene_.IsDrawnLive(kTalker);
			const Smoke now = SmokeOf(kTalker);
			const double change = Difference(now, before);
			if (isLive != wasLive)
			{
				++switches;
				largestAtSwitch = (std::max)(largestAtSwitch, change);
				Tell("%s: his smoke changes by %.1f", isLive ? "drawn live" : "one of the others again", change);
			}
			else
			{
				++others;
				sumOfOthers += change;
			}
			wasLive = isLive;
			before = now;
		}
		const double usual = sumOfOthers / others;
		Tell("usually by %.1f from one drawing to the next", usual);
		Check(switches == 2 && largestAtSwitch < 4 * usual + 1,
		      "one talks and is quiet again: his smoke doesn't jump");
	}

	void SmokeTest::WatchInFight()
	{
		scene_.SetFighting({0, 1, 2, 3, 4, 5, 6, 7, 8}, true);
		scene_.Run(0.9);
		SaveAll("all_just_alerted.png");
		scene_.Run(2);
		if (scene_.kind.alertPicture)
		{
			face::Pose red = usual_;
			red.picture.red = true;
			const Smoke grey = std::exchange(without_, SmokeIn(artist_.Draw(red)));
			const SmokeOfMany smoke = Watch(5);
			Check(smoke.least > 3 && smoke.leastMoving > 0.6 && smoke.mostAlike > 1, "red: their smoke too");
			without_ = grey;
		}
		SaveAll("all_red.png");
		scene_.SetFighting({0, 1, 2, 3, 4, 5, 6, 7, 8}, false);
		scene_.Run(5);
	}

	void SmokeTest::GoAway()
	{
		constexpr int kFarthest = GroupScene::kRobots - 1;
		constexpr int kNearer = 1;
		constexpr int kMostTries = 20;
		scene_.game.player.MoveTo(-1500);
		scene_.Run(1);
		Smoke farBefore;
		Smoke nearBefore;
		const IDirect3DTexture9* drawing = nullptr;
		// each of the shared drawings has its smoke in another place: it has to be the same one before and after
		for (int i = 0; i < kMostTries && drawing != scene_.Shown(kFarthest); ++i)
		{
			drawing = scene_.Shown(kFarthest);
			farBefore = SmokeOf(kFarthest);
			nearBefore = SmokeOf(kNearer);
			scene_.Run(0.5);
		}
		const double farAmount = Difference(farBefore, without_);
		const double farChange = Difference(SmokeOf(kFarthest), farBefore);
		const double nearChange = Difference(SmokeOf(kNearer), nearBefore);
		Tell("far away: %.1f of smoke, moves by %.1f; nearer by %.1f", farAmount, farChange, nearChange);
		Check(farAmount > 3 && farChange < 0.6 && nearChange > 0.8, "42 m away it stands still, nearer it moves");
		scene_.WalkFarAway();
		scene_.Run(4);
		Check(scene_.AllShowGamePicture(), "and far away they have the game's picture again");
	}
}

void TestSmoke(const RobotKind& kind, const Voices& voices)
{
	const auto test = std::make_unique<SmokeTest>(kind, voices);  // too large for the stack
	test->Run();
}

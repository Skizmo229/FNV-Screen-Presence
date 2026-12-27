// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See security_cameras_test.h. Which camera a screen shows is told by a very small picture of it: that stays alike
// while the camera only pans or has grain.
#include "security_cameras_test.h"

#include "engine/game_data.h"
#include "made_up_game/game.h"
#include "made_up_game/graphics.h"
#include "made_up_game/made_up_time.h"
#include "made_up_game/model.h"
#include "settings/config.h"
#include "shared/checks.h"
#include "shared/files.h"
#include "shared/film.h"
#include "shared/picture.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <numeric>

namespace
{
	using namespace made_up_game;

	constexpr int kTextureSize = 1024;

	// Where on the texture each screen is. The first one can't be seen in the game; the last one is the dark glass
	// behind Mr. House.
	struct ScreenPlace
	{
		int x;
		int y;
		int size;
	};
	constexpr ScreenPlace kPlaces[] = {
		{0, 0, 512}, {512, 0, 512}, {512, 512, 512}, {256, 512, 256}, {0, 768, 256}, {256, 768, 256}, {0, 512, 256},
	};
	constexpr int kPlaceCount = static_cast<int>(std::size(kPlaces));
	constexpr int kDarkGlass = kPlaceCount - 1;
	constexpr int kCameras = kPlaceCount - 1;

	// A picture of a screen with so few points that only what the camera is pointed at can be told.
	constexpr int kTinySize = 16;
	using TinyPicture = std::array<double, kTinySize * kTinySize>;
	using TinyPictures = std::array<TinyPicture, kPlaceCount>;

	TinyPicture MakeTiny(const Picture& texture, const ScreenPlace& place)
	{
		TinyPicture tiny;
		const int block = place.size / kTinySize;
		for (int y = 0; y < kTinySize; ++y)
		{
			for (int x = 0; x < kTinySize; ++x)
			{
				const int left = place.x + x * block;
				const int top = place.y + y * block;
				tiny[y * kTinySize + x] = MeanBrightness(texture, kGreen, {left, top, left + block, top + block}, 2);
			}
		}
		return tiny;
	}

	double MeanOf(const TinyPicture& picture)
	{
		return std::accumulate(picture.begin(), picture.end(), 0.0) / picture.size();
	}

	// 1: the same picture, maybe lighter or darker; about 0: they have nothing to do with each other.
	double Likeness(const TinyPicture& a, const TinyPicture& b)
	{
		const double meanA = MeanOf(a);
		const double meanB = MeanOf(b);
		double both = 0;
		double onlyA = 1e-9;
		double onlyB = 1e-9;
		for (size_t i = 0; i < a.size(); ++i)
		{
			both += (a[i] - meanA) * (b[i] - meanB);
			onlyA += (a[i] - meanA) * (a[i] - meanA);
			onlyB += (b[i] - meanB) * (b[i] - meanB);
		}
		return both / sqrt(onlyA * onlyB);
	}
	constexpr double kOtherCamera = 0.6;  // less than that

	class SecurityCamerasTest
	{
	public:
		SecurityCamerasTest();
		void Run();

	private:
		void ComeToPenthouse();
		void WatchThem();
		void ChangeSettings();
		void ChangeOften();
		void Leave();

		void RunFrames(double seconds) { frames_.Run(seconds); }
		TinyPictures LookAtAll();
		double ChangeIn(double seconds);

		Game game_;
		Graphics graphics_;
		GameTexture cameras_{graphics_, "textures\\dungeons\\nvlucky38\\NVPenthouseMetalConsoleScreen01.dds"};
		GameTexture glow_{graphics_, "textures\\dungeons\\nvlucky38\\NVPenthouseMetalConsoleScreen01_g.dds"};
		Reference console_{engine::kHouseScreens[0], game_.room};
		ModelRoot root_{console_};
		Frames frames_;
		Picture seen_{kTextureSize, kTextureSize};
		Film film_{"cameras.mp4", kTextureSize, kTextureSize, 25};
		int frameCount_ = 0;
		int changesUsually_ = 0;  // to another camera, in 24 s
	};

	SecurityCamerasTest::SecurityCamerasTest()
	{
		ListTextures({&cameras_, &glow_});
		console_.SetModel(&root_);
		game_.Add(console_);
		frames_.afterFrame = [this] {
			if (frameCount_++ % 2 == 0 && ReadTexture(cameras_.Shown(), 0, seen_))
				film_.Add(seen_);
		};
	}

	void SecurityCamerasTest::Run()
	{
		LoadConfig();
		g_config.clipFolder = FolderWithoutVideos();  // Mr. House himself isn't tested here
		ComeToPenthouse();
		WatchThem();
		ChangeSettings();
		ChangeOften();
		Leave();
		frames_.TellDurations();
	}

	void SecurityCamerasTest::ComeToPenthouse()
	{
		game_.player.MoveTo(-9000);
		RunFrames(1);
		Check(cameras_.ShowsOriginal() && glow_.ShowsOriginal(), "far from the penthouse: the game's own pictures");
		game_.player.MoveTo(300);
		RunFrames(2);
		Picture glow;
		ReadTexture(glow_.Shown(), 0, glow);
		LookAtAll();
		Check(!cameras_.ShowsOriginal() && !glow_.ShowsOriginal() && cameras_.Shown() != glow_.Shown() &&
		          seen_.width == kTextureSize && glow.width == kTextureSize,
		      "there: the cameras and their glow are ours");
	}

	TinyPictures SecurityCamerasTest::LookAtAll()
	{
		TinyPictures all;
		ReadTexture(cameras_.Shown(), 0, seen_);
		for (int i = 0; i < kPlaceCount; ++i)
			all[i] = MakeTiny(seen_, kPlaces[i]);
		return all;
	}

	void SecurityCamerasTest::WatchThem()
	{
		constexpr double kStillTheSame = 0.9;
		constexpr double kExactlyTheSame = 0.99999;
		const TinyPictures first = LookAtAll();
		TinyPictures before = first;
		int changes[kPlaceCount] = {};
		int pans = 0;
		double panned = 0;
		for (double passed = 0; passed < 24; passed += 0.4)
		{
			RunFrames(0.4);
			const TinyPictures now = LookAtAll();
			for (int i = 0; i < kPlaceCount; ++i)
			{
				const double likeness = Likeness(now[i], before[i]);
				changes[i] += likeness < kOtherCamera;
				if (i == kDarkGlass || likeness <= kStillTheSame || likeness >= kExactlyTheSame)
					continue;
				panned += 1 - likeness;
				++pans;
			}
			before = now;
		}
		changesUsually_ = std::accumulate(changes, changes + kCameras, 0);
		Tell("24 s of cameras: other pictures %d %d %d | %d %d %d, the dark one %d times; %d times the same camera, "
		     "moved a little (%.4f)",
		     changes[0], changes[1], changes[2], changes[3], changes[4], changes[5], changes[kDarkGlass], pans,
		     panned / (std::max)(1, pans));
		Check(changes[1] + changes[2] > 0 && changes[4] + changes[5] > 0 && pans > 100,
		      "the screens change cameras now and then, and pan in between");
		Check(changes[kDarkGlass] == 0 && Likeness(first[kDarkGlass], before[kDarkGlass]) > 0.9999,
		      "the glass behind Mr. House stays as it is");
	}

	// How much the texture is another one after that time.
	double SecurityCamerasTest::ChangeIn(double seconds)
	{
		LookAtAll();
		const Picture before = seen_;
		RunFrames(seconds);
		LookAtAll();
		return Difference(seen_, before, kGreen);
	}

	// All of it off, then only the grain, then only the turning.
	void SecurityCamerasTest::ChangeSettings()
	{
		g_config.cameraNoise = 0;
		g_config.cameraPan = false;
		g_config.cameraSwitchEvery = 0;
		g_config.cameraLostEvery = 0;
		RunFrames(2.5);
		const double allOff = ChangeIn(3);
		g_config.cameraNoise = 200;
		RunFrames(1.5);
		const double muchGrain = ChangeIn(1.5);
		g_config.cameraNoise = 100;
		RunFrames(1.5);
		const double usualGrain = ChangeIn(1.5);
		g_config.cameraNoise = 0;
		g_config.cameraPan = true;
		RunFrames(1.5);
		const double panning = ChangeIn(3);
		Tell("how much the pictures change: all off %.3f, only grain %.2f (as usual) and %.2f (200 %%), only turning "
		     "%.2f",
		     allOff, usualGrain, muchGrain, panning);
		Check(allOff == 0 && usualGrain > 1 && muchGrain > 1.25 * usualGrain && panning > 0.5,
		      "CameraPan, CameraNoise, CameraSwitchEvery=0, CameraLostEvery=0: each does what it says; all off, the "
		      "pictures stand still");
	}

	void SecurityCamerasTest::ChangeOften()
	{
		g_config.cameraNoise = 100;
		g_config.cameraSwitchEvery = 1;
		int changes = 0;
		TinyPictures before = LookAtAll();
		for (double passed = 0; passed < 8; passed += 0.4)
		{
			RunFrames(0.4);
			const TinyPictures now = LookAtAll();
			for (int i = 0; i < kCameras; ++i)
				changes += Likeness(now[i], before[i]) < kOtherCamera;
			before = now;
		}
		Tell("CameraSwitchEvery=1: %d other pictures in 8 s (before: %d in 24 s)", changes, changesUsually_);
		Check(changes >= 7, "and they change cameras as often as that");
	}

	void SecurityCamerasTest::Leave()
	{
		game_.player.MoveTo(9000);
		RunFrames(3.8);
		Check(cameras_.ShowsOriginal() && glow_.ShowsOriginal(), "gone: the game's pictures are back");
		Check(cameras_.HoldersOfOriginal() == 1 && glow_.HoldersOfOriginal() == 1, "and nobody else holds them");
	}
}

void TestSecurityCameras()
{
	static SecurityCamerasTest test;
	test.Run();
}

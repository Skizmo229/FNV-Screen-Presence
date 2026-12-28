// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See house_console_test.h. Only the parts of the plugin that care for this run, as in glitches_test.cpp.
#include "house_console_test.h"

#include "engine/game_data.h"
#include "idle_movement.h"
#include "made_up_game/animations.h"
#include "made_up_game/game.h"
#include "made_up_game/made_up_time.h"
#include "made_up_game/model.h"
#include "plugin_insides.h"
#include "settings/config.h"
#include "shared/checks.h"
#include "test_settings.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace
{
	using namespace made_up_game;
	using engine::Placement;

	// The parts of the console on which something is seen, in the order of the array below.
	enum PartOfConsole
	{
		kHousePicture,
		kFirstCamera,
		kSecondCamera,
		kThirdCamera,
		kLightLine,
		kParts
	};
	constexpr const char* kPartNames[kParts] = {
		"##ConnectionLost:0", "##SmallScreen2:0", "##SmallScreen3:0", "##Object01:0", "##House_ScreeScanline:0",
	};

	struct ConsolePart
	{
		explicit ConsolePart(const char* name) : glass(name) { glass.SetTexturing(&place.Texturing()); }

		Part glass;
		MovingPicture place;
	};

	// Where the animation of a long speech wants each picture. Measured in specialidle_housetalk01.kf.
	Placement PlaceInSpeech(int part, double seconds)
	{
		const auto isBetween = [seconds](double begin, double end) { return seconds > begin && seconds < end; };
		if (part == kHousePicture && isBetween(11, 11.8))
			return {0, static_cast<float>((seconds - 11) / 0.8), 0, 1, 1.6f};
		if (part == kFirstCamera && isBetween(14.8, 30))
			return {1.025f, 0.845f, 0.035f, 0.484f, 0.597f};
		if (part == kFirstCamera && seconds >= 30)
			return {0.039f, 0.046f, 0, 1.052f, 1.052f};
		if (part == kSecondCamera && isBetween(18, 27.4))
			return {0.5f, -0.49f, 0, 2, 2};
		if (part == kThirdCamera && isBetween(25.2, 32.7))
			return {-0.559f, 0.058f, 0, 0.5f, 0.5f};
		if (part == kLightLine)
			return {0, static_cast<float>(seconds / 40), 0, 1, 1};
		return {};
	}

	class HouseConsoleTest
	{
	public:
		HouseConsoleTest();
		void Run();

	private:
		using Seconds = std::array<double, kParts>;

		void HoldCamerasStill();
		void GiveBackPlaces();
		void SteadyLight();
		void HideOverlays();
		void BeginAnew();
		void KeepBandRunning();

		Seconds WatchSpeech(bool withCameras);
		float LightWhenWanted(float light);
		void ShowOverlays();

		Game game_;
		Reference console_{engine::kHouseScreens[0], game_.room};
		ModelRoot root_{console_};
		std::array<ConsolePart, kParts> parts_{
			ConsolePart(kPartNames[0]), ConsolePart(kPartNames[1]), ConsolePart(kPartNames[2]),
			ConsolePart(kPartNames[3]), ConsolePart(kPartNames[4]),
		};
		CameraPictures cameras_;  // the plugin's, which holds the pictures of the small screens still
		Material light_;
		LightAnimation lightAnimation_{light_};
	};

	HouseConsoleTest::HouseConsoleTest()
	{
		root_.SetChildren({&parts_[0].glass, &parts_[1].glass, &parts_[2].glass, &parts_[3].glass, &parts_[4].glass});
		console_.SetModel(&root_);
		game_.Add(console_);
	}

	void HouseConsoleTest::Run()
	{
		UseUsualSettings();
		HoldCamerasStill();
		GiveBackPlaces();
		SteadyLight();
		HideOverlays();
		BeginAnew();
		KeepBandRunning();
	}

	// Lets the animation of a speech run for 40 s, and says how long each picture was out of its place.
	HouseConsoleTest::Seconds HouseConsoleTest::WatchSpeech(bool withCameras)
	{
		constexpr double kFrameSeconds = 1 / 60.0;
		constexpr int kFrames = 40 * 60;
		constexpr double kTolerance = 0.02;
		Seconds outOfPlace = {};
		for (int frame = 0; frame < kFrames; ++frame)
		{
			g_pictureRolls.Frame(TimeNow());
			if (withCameras)
				cameras_.Frame(TimeNow());
			for (int i = 0; i < kParts; ++i)
			{
				parts_[i].place.Write(PlaceInSpeech(i, frame * kFrameSeconds));
				if (idle_movement::IsAway(parts_[i].place.Seen(), kTolerance))
					outOfPlace[i] += kFrameSeconds;
			}
			AdvanceTime(kFrameSeconds);
		}
		Tell("%s: out of place for %.1f %.1f %.1f %.1f %.1f s of 40 (his picture, the three beside it, the lines on "
		     "it)",
		     withCameras ? "with our cameras" : "without them", outOfPlace[0], outOfPlace[1], outOfPlace[2],
		     outOfPlace[3], outOfPlace[4]);
		return outOfPlace;
	}

	void HouseConsoleTest::HoldCamerasStill()
	{
		constexpr double kNever = 0.05;
		g_config.bigScreenRollEvery = 0;  // whenever the game does it
		Seconds outOfPlace = WatchSpeech(false);
		Check(outOfPlace[kHousePicture] > 0.7 && outOfPlace[kFirstCamera] > 20 && outOfPlace[kSecondCamera] > 9 &&
		          outOfPlace[kThirdCamera] > 7,
		      "as the game has it: the small screens are out of their places for a long time");
		outOfPlace = WatchSpeech(true);
		Check(cameras_.Count() == 3 && outOfPlace[kFirstCamera] < kNever && outOfPlace[kSecondCamera] < kNever &&
		          outOfPlace[kThirdCamera] < kNever,
		      "while our cameras are on, each of them stays exactly on its own view");
		Check(outOfPlace[kHousePicture] > 0.7 && outOfPlace[kLightLine] > 30,
		      "his own picture rolls as in the original, and the lines on it move");
		g_config.bigScreenRolls = false;
		outOfPlace = WatchSpeech(true);
		Check(outOfPlace[kHousePicture] < kNever && outOfPlace[kLightLine] > 30,
		      "BigScreenRolls=0: his picture doesn't roll any more, and the lines on it still move");
		g_config.bigScreenRolls = true;
	}

	void HouseConsoleTest::GiveBackPlaces()
	{
		cameras_.Leave();
		g_pictureRolls.Leave("test");
		bool isUntouched = true;
		for (ConsolePart& part : parts_)
			isUntouched = isUntouched && part.place.IsUntouched() && part.place.Texturing().Holders() == 1;
		Check(isUntouched, "our cameras are switched off, or the player leaves: everything is as the game made it");
	}

	// The animation wants the light to be so bright; how bright is it in the next frame?
	float HouseConsoleTest::LightWhenWanted(float light)
	{
		lightAnimation_.Write(light);
		AdvanceTime(0.3);
		g_bigScreenLight.Frame(TimeNow());
		return light_.Light();
	}

	// His light drops all the time by a few percent.
	void HouseConsoleTest::SteadyLight()
	{
		constexpr float kSame = 0.0001f;
		constexpr float kNearly = 0.001f;
		parts_[kHousePicture].glass.SetMaterial(&light_);
		LightWhenWanted(0.94f);
		Check(LightWhenWanted(0.88f) == 0.88f && !g_bigScreenLight.Count() && lightAnimation_.IsUntouched(),
		      "BigScreenFlicker=100: his light is left to the game");
		g_config.bigScreenFlicker = 0;
		LightWhenWanted(0.94f);
		const float low = LightWhenWanted(0.88f);
		const float high = LightWhenWanted(0.95f);
		const float off = LightWhenWanted(0);
		g_config.bigScreenFlicker = 200;
		const float twice = LightWhenWanted(0.88f);
		Tell("his light when the game wants 0.88 and 0.95: with 0 %% %.3f and %.3f, with 200 %% %.3f; when it's "
		     "switched off %.3f",
		     low, high, twice, off);
		Check(fabsf(low - high) < kSame && fabsf(low - 0.935f) < kNearly && fabsf(twice - 0.825f) < kNearly && off == 0,
		      "0: it's steady; 200: twice as deep; and when he goes, his light goes");
		g_config.bigScreenFlicker = 100;
		LightWhenWanted(0.9f);
		Check(lightAnimation_.IsUntouched() && light_.Holders() == 1, "100 again: the game has his light back");
	}

	// At the end of the game's animation his picture is a whole turn further than at the beginning. When it starts anew,
	// the game mixes the two for one frame.
	void HouseConsoleTest::BeginAnew()
	{
		constexpr double kFrameSeconds = 1 / 60.0;
		MovingPicture& picture = parts_[kHousePicture].place;
		int framesOff = 0;
		const auto run = [&](float place, int frames) {
			for (int i = 0; i < frames; ++i)
			{
				picture.Write({0, place, 0, 1, 1});
				g_pictureRolls.Frame(TimeNow());
				framesOff += idle_movement::IsAway(picture.Seen(), 0.02);
				AdvanceTime(kFrameSeconds);
			}
		};
		run(0, 30);
		run(1, 60);
		run(0.5f, 1);
		run(0, 60);
		Check(!framesOff, "a new line starts the animation anew: his picture doesn't jump away for a moment");
		for (int step = 1; step < 48; ++step)
			run(step / 48.0f, 1);
		Tell("a real roll of 47 frames is seen in %d of them", framesOff);
		Check(framesOff >= 40, "but a real roll is still seen");
		run(1, 60);
		g_pictureRolls.Leave("test");
	}

	// The band of light goes on where it is, when the animation starts anew or another one has another speed.
	void HouseConsoleTest::KeepBandRunning()
	{
		constexpr double kFrameSeconds = 1 / 60.0;
		constexpr float kBegin = 1.1f;     // as in the game's animations
		constexpr float kSlow = 0.029f;    // in a second: he talks
		constexpr float kQuick = 0.058f;   // he waits
		MovingPicture& band = parts_[kLightLine].place;
		float before = kBegin;
		float longest = 0;
		float shortest = 1;
		const auto run = [&](float speed, double seconds) {
			for (double passed = 0; passed < seconds; passed += kFrameSeconds)
			{
				band.Write({0, kBegin + speed * static_cast<float>(passed), 0, 0.9f, 1.7f});
				g_lightBand.Frame(TimeNow());
				const float step = band.Seen().v - before;
				before = band.Seen().v;
				longest = std::max(longest, step);
				shortest = std::min(shortest, step);
				AdvanceTime(kFrameSeconds);
			}
		};
		run(kSlow, 1);
		longest = 0;
		shortest = 1;
		run(kSlow, 7);
		run(kQuick, 12);
		run(kSlow, 9);
		constexpr float kTolerance = 0.0001f;
		const float slowest = kSlow * static_cast<float>(kFrameSeconds);
		const float quickest = kQuick * static_cast<float>(kFrameSeconds);
		Tell("the band moves by %.5f to %.5f in a frame; the animations want %.5f to %.5f", shortest, longest, slowest,
		     quickest);
		Check(g_lightBand.Count() == 1 && shortest > slowest - kTolerance && longest < quickest + kTolerance &&
		          band.Seen().high == 1.7f,
		      "the band of light runs on evenly, however often the animation starts anew");
		g_lightBand.Leave();
		Check(band.IsUntouched() && band.Texturing().Holders() == 1, "and the game gets it back");
	}

	void HouseConsoleTest::ShowOverlays()
	{
		AdvanceTime(0.3);
		g_glassOverlays.Frame(TimeNow());
	}

	void HouseConsoleTest::HideOverlays()
	{
		constexpr uint32_t kOtherFlag = 0x20;  // has to stay
		Part& reflection = parts_[kFirstCamera].glass;
		Part& line = parts_[kLightLine].glass;
		Part& picture = parts_[kHousePicture].glass;
		reflection.SetName("House_ScreeReflection:0");
		reflection.Flags() = kOtherFlag;
		line.Flags() = kOtherFlag;

		ShowOverlays();
		const bool areBothSeen = !reflection.IsHidden() && !line.IsHidden();
		g_config.bigScreenLine = false;
		ShowOverlays();
		const bool isOnlyLineHidden = !reflection.IsHidden() && line.IsHidden();
		g_config.glassShine = false;
		g_config.bigScreenLine = true;
		ShowOverlays();
		const bool isOnlyReflectionHidden = reflection.IsHidden() && !line.IsHidden() && !picture.IsHidden();
		g_config.glassShine = true;
		ShowOverlays();
		Check(areBothSeen && isOnlyLineHidden && isOnlyReflectionHidden && reflection.Flags() == kOtherFlag &&
		          line.Flags() == kOtherFlag,
		      "the light line and the reflection can be hidden, each on its own, and come back");
	}
}

void TestHouseConsole()
{
	static HouseConsoleTest test;  // the plugin's cameras may never be destroyed
	test.Run();
}

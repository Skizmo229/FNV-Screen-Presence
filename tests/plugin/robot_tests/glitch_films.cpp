// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See glitch_films.h.
#include "glitch_films.h"

#include "effects/glitch_shapes.h"
#include "face_artist.h"
#include "faces/acting/face_acting.h"
#include "faces/drawing/smaller_copies.h"
#include "faces/face_limits.h"
#include "made_up_game/game.h"
#include "plugin_insides.h"
#include "shared/checks.h"
#include "shared/film.h"
#include "shared/picture.h"
#include "util/random.h"
#include "util/shuffle_bag.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <vector>

namespace
{
	using Points = std::vector<uint8_t>;  // a drawing: blue, green, red and an unused byte for each point

	constexpr int kFaceSize = face::kPictureSize;
	constexpr double kNever = -99;
	constexpr double kGameBrightness = 2.1;  // the game shows a screen so many times as bright as its texture

	// How bright the glass is at a place, both from 0 to 1: it has round corners, and nothing beyond them.
	double GlassBrightness(double x, double y)
	{
		const double fromMiddle = pow(fabs(2 * x - 1), 5) + pow(fabs(2 * y - 1), 5);
		return std::clamp((1.02 - fromMiddle) * 9, 0.0, 1.0) * kGameBrightness;
	}

	double PartOfOne(double number)
	{
		return number - floor(number);
	}

	// The mean of the four points around a place in the face, both from 0 to 1.
	double SmoothPoint(const Points& face, double x, double y, int channel)
	{
		const int column = static_cast<int>(PartOfOne(x) * (kFaceSize - 2));
		const int row = static_cast<int>(PartOfOne(y) * (kFaceSize - 2));
		int sum = 0;
		for (int down = 0; down < 2; ++down)
		{
			for (int right = 0; right < 2; ++right)
			{
				const size_t point = static_cast<size_t>(row + down) * kFaceSize + column + right;
				sum += face[point * face::kBytesPerPoint + channel];
			}
		}
		return sum / 4.0;
	}

	// A square part of a film.
	struct Window
	{
		int left;
		int top;
		int size;
	};

	// Shows a face on its glass, rolled and darkened like that, in one part of the film.
	void ShowOnGlass(const Points& face, const engine::Placement& roll, float missingLight, const Window& window,
	                 Picture& film)
	{
		for (int row = 0; row < window.size; ++row)
		{
			for (int column = 0; column < window.size; ++column)
			{
				const double x = (column + 0.5) / window.size;
				const double y = (row + 0.5) / window.size;
				const double brightness = GlassBrightness(x, y) * (1 - missingLight);
				const double faceX = (x - 0.5) * roll.wide + 0.5;
				const double faceY = (y - 0.5) * roll.high + 0.5 + roll.v;
				uint8_t* point = film.At(window.left + column, window.top + row);
				for (int channel = 0; channel < 3; ++channel)
				{
					const double light = SmoothPoint(face, faceX, faceY, channel) * brightness;
					point[channel] = static_cast<uint8_t>((std::min)(255.0, light));
				}
			}
		}
	}

	engine::Placement RollNow(int shape, double seconds)
	{
		engine::Placement roll;
		RollAt(shape, seconds, roll);
		return roll;
	}

	// A robot with its face, and the glitches that it has now.
	struct GlitchingRobot
	{
		explicit GlitchingRobot(const wchar_t* faceFile) : artist(faceFile) { acting.UseManners(artist.Manners()); }

		FaceArtist artist;
		face::FaceActing acting;
		Points picture;
		ShuffleBag rolls;
		ShuffleBag lightDrops;
		int roll = 0;
		int lightDrop = 0;
		double rollAt = kNever;
		double lightDropAt = kNever;
	};

	void BeginGlitch(GlitchingRobot& robot, int which, double now)
	{
		constexpr uint32_t kAllShapes = (1u << kGlitchShapes) - 1;
		switch (insides::NextGlitch(which + 1, now))
		{
		case RandomGlitches::kSlip:
			robot.acting.Slip(0.65, 0.4);
			Tell("%.2f s: %d slips", now, which);
			break;
		case RandomGlitches::kRoll:
			robot.roll = robot.rolls.Draw(kAllShapes);
			robot.rollAt = now;
			Tell("%.2f s: %d rolls", now, which);
			break;
		case RandomGlitches::kLightDrop:
			robot.lightDrop = robot.lightDrops.Draw(kAllShapes);
			robot.lightDropAt = now;
			Tell("%.2f s: the light of %d drops", now, which);
			break;
		case RandomGlitches::kNone:
			break;
		}
	}
}

void FilmGlitchShapes(const std::wstring& faceFile, bool isLight)
{
	constexpr int kSize = 480;
	constexpr int kRate = 60;
	constexpr double kSecondsEach = 2.5;
	constexpr double kSecondsBefore = 0.8;
	FaceArtist artist(faceFile);
	face::Pose pose;
	pose.expression = artist.Manners().calm;
	artist.Drawing().HoldStill(pose, 1);
	Points face;
	artist.Drawing().Draw(pose, face);

	Film film(isLight ? "light.mp4" : "roll.mp4", kSize, kSize, kRate);
	Picture picture(kSize, kSize);
	for (int shape = 0; shape < kGlitchShapes; ++shape)
	{
		for (int i = 0; i < kSecondsEach * kRate; ++i)
		{
			const double seconds = static_cast<double>(i) / kRate - kSecondsBefore;
			const engine::Placement roll = isLight ? engine::Placement{} : RollNow(shape, seconds);
			const float missing = isLight ? MissingLightAt(shape, seconds) : 0;
			ShowOnGlass(face, roll, missing, {0, 0, kSize}, picture);
			film.Add(picture);
		}
	}
}

void FilmRobotsWithGlitches(double seconds, int number)
{
	constexpr int kSize = 320;
	constexpr int kRate = 50;
	constexpr int kColumns = 2;
	const made_up_game::Game game;  // the glitches ask it for the robots, to let them crackle; it knows none
	RandomSource().seed(number);
	std::deque<GlitchingRobot> robots;
	for (const wchar_t* name : {L"Victor", L"Jane", L"Police", L"Army"})
		robots.emplace_back((std::wstring(L"ScreenPresence_") + name + L".dat").c_str());

	const int rows = static_cast<int>(robots.size()) / kColumns;
	Film film("glitches.mp4", kColumns * kSize, rows * kSize, kRate);
	Picture picture(kColumns * kSize, rows * kSize);
	for (int i = 0; i < seconds * kRate; ++i)
	{
		const double now = static_cast<double>(i) / kRate;
		for (int which = 0; which < static_cast<int>(robots.size()); ++which)
		{
			GlitchingRobot& robot = robots[which];
			BeginGlitch(robot, which, now);
			face::Pose pose;
			if (robot.acting.Next(now, robot.artist.Drawing().Face(), pose))
				robot.artist.Drawing().Draw(pose, robot.picture);
			const Window window = {which % kColumns * kSize, which / kColumns * kSize, kSize};
			ShowOnGlass(robot.picture, RollNow(robot.roll, now - robot.rollAt),
			            MissingLightAt(robot.lightDrop, now - robot.lightDropAt), window, picture);
		}
		film.Add(picture);
	}
}

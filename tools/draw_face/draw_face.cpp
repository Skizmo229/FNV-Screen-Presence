// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Draws a face without the game, with the same code that draws in it: so what is judged on the page of the lines
// (tools/screenpresence/review) is what is played, and the drawings can be compared with those of the Python tools.
//
//     draw_face.exe robot|big-screen <face file> <every> <output> <seconds> [<what> <when>]...
//
//         Draws so many seconds of the face, 12.5 pictures a second, on a robot's screen (1024 x 1024) or on the big
//         screen in the penthouse, if the face has one (its size is printed). Only every so many-th picture is
//         written: blue, green, red and an unused byte for each point.
//
//         output: a file; or "|" and a command, which gets the pictures through its standard input. With a command the
//         robot is alive: it also blinks and looks around between its lines. With ">" instead of "|" it doesn't.
//
//         what, when: the name of a line, which begins at that second; or something that happens then:
//             fight, calm          the screen turns red, or grey again
//             wary, trust          something makes the robot suspicious, or doesn't any longer
//             look:-3 to look:3    the player is so far to a side, and the eyes follow
//             turn:-3 to turn:3    the robot's body turns to a side; 0 = back again
//             slip, glitch         the picture slips, a little or badly
//             hurt, bash           something hits the robot, lightly or hard
//             dies                 something kills it; the screen goes off with "off" 0.6 s later
//             off, on              the screen goes off, or on again
//             boot:<Name>          a script gives it the face in ScreenPresence_<Name>.dat, from the same folder
//             colour:<name>        its screen is usual, amber, green or blue from now on, or has a colour such as
//                                  FF8800; it stops what it is saying
#include "face_performance.h"
#include "picture_output.h"

#include "faces/drawing/smaller_copies.h"
#include "faces/face_limits.h"
#include "util/clock.h"
#include "util/log.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <vector>

namespace
{
	constexpr int kWrongUsage = 2;

	struct Order
	{
		bool isBigScreen;
		std::wstring faceFile;
		int every;
		std::wstring output;
		double seconds;
		std::vector<Cue> cues;  // in the order of their times
	};

	// How long the drawings took.
	class DrawingTimes
	{
	public:
		void Add(double seconds)
		{
			all_ += seconds;
			longest_ = (std::max)(longest_, seconds);
		}
		void Tell(int drawings) const
		{
			printf("%d drawings, %.1f ms each, longest %.1f ms\n", drawings, all_ * 1000 / drawings, longest_ * 1000);
		}

	private:
		double all_ = 0;
		double longest_ = 0;
	};

	// Whether a new drawing is due since the last frame.
	bool IsNewStep(double time, double frameSeconds)
	{
		const auto stepAt = [](double moment) { return floor(moment / face::kStepSeconds + 1e-6); };
		return stepAt(time) != stepAt(time - frameSeconds);
	}

	void Draw(const Order& order)
	{
		constexpr double kFrameSeconds = face::kStepSeconds / 4;  // as in a game with 50 pictures a second
		constexpr double kRounding = 1e-6;
		FacePerformance performance(order.faceFile, order.isBigScreen);
		PictureOutput output(order.output);
		performance.SetLively(output.WantsLively());
		printf("%zu lines, %dx%d\n", performance.Face().lines.size(), performance.Width(), performance.Height());
		const size_t bytes = static_cast<size_t>(performance.Width()) * performance.Height() * face::kBytesPerPoint;

		DrawingTimes times;
		std::vector<uint8_t> picture;
		int drawings = 0;
		size_t nextCue = 0;
		for (double time = 0; time < order.seconds - kRounding; time += kFrameSeconds)
		{
			if (nextCue < order.cues.size() && time >= order.cues[nextCue].at - kRounding)
				performance.Perform(order.cues[nextCue++], time);
			const double began = NowSeconds();
			switch (performance.DrawNext(time, picture))
			{
			case FacePerformance::Result::kDrawn:
				times.Add(NowSeconds() - began);
				if (drawings++ % order.every == 0)
					output.Write(picture, bytes);
				break;
			case FacePerformance::Result::kSnow:
				output.Write(picture, bytes);
				break;
			case FacePerformance::Result::kNothing:
				// a dark screen isn't drawn again, but a film needs it all the same
				if (output.IsCommand() && !performance.IsScreenOn() && IsNewStep(time, kFrameSeconds) &&
				    drawings++ % order.every == 0)
					output.Write(picture, bytes);
				break;
			}
		}
		times.Tell(drawings);
	}

	std::vector<Cue> ReadCues(const std::vector<std::wstring>& words, size_t first)
	{
		std::vector<Cue> cues;
		for (size_t i = first; i + 1 < words.size(); i += 2)
			cues.push_back({Narrow(words[i]), _wtof(words[i + 1].c_str())});
		return cues;
	}

	int Run(const std::vector<std::wstring>& words)
	{
		const std::wstring what = words.empty() ? L"" : words[0];
		if ((what == L"robot" || what == L"big-screen") && words.size() >= 5)
		{
			Draw({what == L"big-screen", words[1], _wtoi(words[2].c_str()), words[3], _wtof(words[4].c_str()),
			      ReadCues(words, 5)});
			return 0;
		}
		printf("The usage is at the top of tools/draw_face/draw_face.cpp.\n");
		return kWrongUsage;
	}
}

int wmain(int count, wchar_t** words)
{
	try
	{
		return Run({words + 1, words + count});
	}
	catch (const std::exception& problem)
	{
		printf("%s\n", problem.what());
		return 1;
	}
}

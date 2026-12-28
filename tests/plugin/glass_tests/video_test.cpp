// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The glass over Mr. House's videos, which a thread of its own draws (glass/glass_worker.h). See glass_tests.h.
#include "glass_tests.h"

#include "glass/behind_glass.h"
#include "glass/glass_worker.h"
#include "shared/checks.h"
#include "shared/film.h"
#include "shared/picture.h"
#include "shared/stopwatch.h"
#include "video/playback.h"
#include "video/video_decoder.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
	using crt_glass::kBigScreen;

	Picture FirstPictureOf(const std::wstring& clip)
	{
		VideoDecoder decoder;
		decoder.Start(clip);
		while (!decoder.HasFrame() && !decoder.Finished())
			Sleep(1);
		Picture picture;
		if (!decoder.Peek(picture.points))
			throw std::runtime_error("the clip can be read");
		picture.width = decoder.Width();
		picture.height = decoder.Height();
		return picture;
	}

	// The picture as it is seen from there.
	Picture SeenThrough(const crt_glass::Lens& lens, const Picture& picture, const crt_glass::View& view)
	{
		Picture seen(picture.width, picture.height);
		lens.Draw(picture.points.data(), seen.points.data(), view);
		return seen;
	}

	// What the thread gives back, once it is ready.
	std::vector<uint8_t> WaitForResult(crt_glass::GlassWorker& worker)
	{
		constexpr int kLongestWaitMs = 5000;
		std::vector<uint8_t> result;
		for (int i = 0; i < kLongestWaitMs && !worker.Take(result); ++i)
			Sleep(1);
		return result;
	}

	void WithScanLines(const Picture& video)
	{
		constexpr int kLevels = 4;
		for (const int percent : {50, 100, 200})
		{
			const crt_glass::Lens lens(video.width, video.height, kBigScreen, {kUsualStrength, percent});
			SavePicture("house_lines_" + std::to_string(percent) + ".png", SeenThrough(lens, video, {}));
		}
		crt_glass::SetLook(kBigScreen, {kUsualStrength, 100});
		crt_glass::GlassWorker worker;
		worker.SetPicture(video.points, video.width, video.height, kBigScreen, kLevels);
		const std::vector<uint8_t> result = WaitForResult(worker);
		size_t expected = 0;
		for (int level = 0; level < kLevels; ++level)
			expected += static_cast<size_t>(video.width >> level) * (video.height >> level) * kPointBytes;
		// the smallest copy is about as light as the picture
		Picture smallest(video.width >> 3, video.height >> 3);
		Picture largest(video.width, video.height);
		const bool isComplete = result.size() == expected;
		if (isComplete)
		{
			std::copy(result.end() - smallest.points.size(), result.end(), smallest.points.begin());
			std::copy_n(result.begin(), largest.points.size(), largest.points.begin());
		}
		Check(isComplete && std::fabs(MeanBrightness(smallest, kGreen) - MeanBrightness(largest, kGreen)) < 2,
		      "with scan lines his videos get smaller copies, for when he's further away");
		crt_glass::SetLook(kBigScreen, {kUsualStrength});
	}

	void TheThread(const crt_glass::Lens& lens, const Picture& video)
	{
		crt_glass::GlassWorker worker;
		const Stopwatch stopwatch;
		worker.SetPicture(video.points, video.width, video.height, kBigScreen);
		const double handedOver = stopwatch.Milliseconds();
		std::vector<uint8_t> result = WaitForResult(worker);
		Tell("the game needs %.1f ms to hand a picture over; it is back after %.0f", handedOver,
		     stopwatch.Milliseconds());
		const bool isTheSame = result == SeenThrough(lens, video, {}).points;
		worker.SetView({1, 0});
		const bool turns = WaitForResult(worker) == SeenThrough(lens, video, {1, 0}).points;

		worker.SetPicture(video.points, video.width, video.height, kBigScreen);
		worker.Discard();
		Sleep(60);  // time enough to draw it
		Check(isTheSame && turns && !worker.Take(result),
		      "his videos: the same, and it turns while the picture stands still; what is dropped doesn't come back");
	}

	void TheTimeForOnePicture(const crt_glass::Lens& lens, const Picture& video)
	{
		constexpr double kMostMs = 12;
		Picture seen(video.width, video.height);
		const double milliseconds = BestMilliseconds(
			kMostMs, [&] { lens.Draw(video.points.data(), seen.points.data(), {0.5f, 0}); });
		Tell("one picture of his video takes %.1f ms", milliseconds);
		Check(milliseconds < kMostMs, "there's time for it");
	}
}

void TestVideos(const std::wstring& clip)
{
	StartMediaFoundation();
	const Picture video = FirstPictureOf(clip);
	crt_glass::SetLook(kBigScreen, {kUsualStrength});
	const std::shared_ptr<const crt_glass::Lens> lens = crt_glass::SharedLens(video.width, video.height, kBigScreen);
	SavePicture("house_flat.png", video);
	SavePicture("house_front.png", SeenThrough(*lens, video, {}));
	SavePicture("house_right.png", SeenThrough(*lens, video, {1, 0}));
	SavePicture("house_left.png", SeenThrough(*lens, video, {-1, 0}));
	SavePicture("house_below.png", SeenThrough(*lens, video, {0, -0.6f}));
	WithScanLines(video);
	TheThread(*lens, video);
	TheTimeForOnePicture(*lens, video);
	crt_glass::SetLook(kBigScreen, {});
}

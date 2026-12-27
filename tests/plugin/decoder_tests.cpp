// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Tests of the decoder of the videos (video/video_decoder.h, video_file.h, nv12.h): all pictures of a clip come at
// their times and in the right colours, a loop goes on without a gap, and a file that isn't there does no harm.
//
//     decoder_tests.exe <a clip>
//
// It takes all pictures as fast as they come. How fast that is, tools/measure_videos says.
#include "shared/checks.h"
#include "util/log.h"
#include "video/playback.h"
#include "video/video_decoder.h"

#include <windows.h>

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{
	// Takes the next picture. frame: the last one that was taken, which it replaces. False if there is none any more.
	bool TakeNext(VideoDecoder& decoder, VideoFrame& frame)
	{
		while (!decoder.HasFrame())
		{
			if (decoder.Finished())
				return false;
			Sleep(1);
		}
		// PopUpTo() gives the last one of those that are due: so only a little more time goes by at once
		constexpr MediaTime kShorterThanAPicture = 5 * kMillisecond;
		MediaTime due = frame.time;
		while (!decoder.PopUpTo(due, frame))
			due += kShorterThanAPicture;
		return true;
	}

	// Whether two times are the same, but for rounding.
	bool IsSameTime(MediaTime one, MediaTime other)
	{
		constexpr MediaTime kRounding = kMillisecond / 100;
		return std::llabs(one - other) < kRounding;
	}

	// What the other tests have to know about the clip.
	struct ClipFacts
	{
		int pictures = 0;
		MediaTime length = 0;
		PixelBuffer firstPicture;
	};

	ClipFacts TheTimesOfThePictures(const std::wstring& clip)
	{
		VideoDecoder decoder;
		decoder.Start(clip);
		ClipFacts facts;
		std::vector<MediaTime> times;
		VideoFrame frame;
		while (TakeNext(decoder, frame))
		{
			if (times.empty())
				facts.firstPicture = frame.pixels;
			times.push_back(frame.time);
		}
		facts.pictures = static_cast<int>(times.size());
		facts.length = decoder.EndTime();
		times.push_back(facts.length);
		bool isEven = times.front() == 0 && times.size() > 2;
		for (size_t i = 1; i < times.size(); ++i)
			isEven = isEven && IsSameTime(times[i] - times[i - 1], times[1]);
		Tell("%d pictures of %ux%u, %.2f s", facts.pictures, decoder.Width(), decoder.Height(),
		     ToSeconds(facts.length));
		Check(isEven, "every picture comes at its time, and the clip ends when the last one is over");
		Check(facts.firstPicture.size() == size_t{decoder.Width()} * decoder.Height() * kBytesPerPixel,
		      "a picture has as many points as the decoder says");
		return facts;
	}

	// How far two pictures are from each other, 0 to 255. The unused byte of each point isn't looked at.
	struct Distance
	{
		double mean = 0;
		int most = 0;
	};

	Distance DistanceOf(const PixelBuffer& one, const PixelBuffer& other)
	{
		Distance distance;
		long long sum = 0;
		for (size_t i = 0; i < one.size(); ++i)
		{
			if (i % kBytesPerPixel == kBytesPerPixel - 1)
				continue;
			const int difference = std::abs(one[i] - other[i]);
			sum += difference;
			distance.most = std::max(distance.most, difference);
		}
		distance.mean = static_cast<double>(sum) / (one.size() / kBytesPerPixel * (kBytesPerPixel - 1));
		return distance;
	}

	// The plugin converts the colours by itself, because Windows takes so long for it. It must look the same.
	void TheColours(const std::wstring& clip)
	{
		constexpr int kPictures = 50;
		DecoderOptions options;
		options.windowsConverts = true;
		VideoDecoder own;
		VideoDecoder windows;
		own.Start(clip);
		windows.Start(clip, options);
		VideoFrame ownFrame;
		VideoFrame windowsFrame;
		Distance worst;
		int compared = 0;
		while (compared < kPictures && TakeNext(own, ownFrame) && TakeNext(windows, windowsFrame))
		{
			const Distance distance = DistanceOf(ownFrame.pixels, windowsFrame.pixels);
			worst.mean = std::max(worst.mean, distance.mean);
			worst.most = std::max(worst.most, distance.most);
			++compared;
		}
		Tell("%d pictures: on average %.2f of 255 from Windows' own colours, at most %d", compared, worst.mean,
		     worst.most);
		Check(compared > 1 && worst.mean < 1 && worst.most < 10, "the colours are those that Windows would make");
	}

	void ALoop(const std::wstring& clip, const ClipFacts& facts)
	{
		DecoderOptions options;
		options.loop = true;
		VideoDecoder decoder;
		decoder.Start(clip, options);
		VideoFrame frame;
		int taken = 0;
		while (taken <= facts.pictures && TakeNext(decoder, frame))
			++taken;
		Check(taken == facts.pictures + 1 && frame.pixels == facts.firstPicture && IsSameTime(frame.time, facts.length),
		      "a loop begins anew with its first picture, right after the last one");
	}

	void AFileThatIsntThere(const std::wstring& clip)
	{
		VideoDecoder decoder;
		decoder.Start(clip + L".missing");
		VideoFrame frame;
		const bool hasPicture = TakeNext(decoder, frame);
		Check(!hasPicture && decoder.Failed(), "a file that isn't there: it says so, and nothing else happens");
	}
}

int wmain(int argc, wchar_t** argv)
{
	if (argc != 2)
	{
		printf("usage: decoder_tests.exe <a clip>\n");
		return 2;
	}
	const std::wstring clip = argv[1];
	OpenLog(L"plugin.log");
	StartMediaFoundation();
	const ClipFacts facts = TheTimesOfThePictures(clip);
	TheColours(clip);
	ALoop(clip, facts);
	AFileThatIsntThere(clip);
	return FinishChecks();
}

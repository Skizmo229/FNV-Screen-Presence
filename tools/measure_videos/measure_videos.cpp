// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Tool: measures what Mr. House's videos cost on this computer. The tests don't care how fast it is; this says it.
//
//     measure_videos.exe <folder of his clips>
//
// It takes about half a minute, and tells
//   - how many pictures a second can be decoded, also with Windows' own conversion of the colours, for comparison;
//   - in real time, for some of his lines: how soon he is in position after the game has listed the voice, and how much
//     time each frame of the game loses, with the frames that lost the most;
//   - how much of a processor core the idle takes, which plays all the time in his room.
#include "engine/fallout_nv_1_4_0_525.h"
#include "engine/voices.h"
#include "screens/dialogue_follower.h"
#include "util/clock.h"
#include "util/log.h"
#include "video/clip_player.h"
#include "video/playback.h"
#include "video/video_decoder.h"

#include <windows.h>

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
	constexpr const char* kLines[] = {"vdialoguem_vdialoguemrhous_00116b4f_2", "vdialoguem_vdialoguemrhous_00118a38_1",
	                                  "vdialoguem_vdialoguemrhous_00116b55_1", "vdialoguemrhouse_greeting_00116b50_1"};

	constexpr DWORD kFrameMs = 15;

	std::wstring Wide(const std::string& ascii)
	{
		return std::wstring(ascii.begin(), ascii.end());
	}

	void MeasureDecoding(const std::wstring& path, bool windowsConverts)
	{
		DecoderOptions options;
		options.windowsConverts = windowsConverts;
		VideoDecoder decoder;
		VideoFrame frame;
		int pictures = 0;
		const MediaTime begin = Now();
		decoder.Start(path, options);
		while (!decoder.Finished())
		{
			const int taken = decoder.PopUpTo(LLONG_MAX, frame);
			pictures += taken;
			if (!taken)
				Sleep(1);
		}
		const double seconds = ToSeconds(Now() - begin);
		printf("decoding%s: %d pictures of %ux%u in %.2f s, %.0f a second%s\n",
		       windowsConverts ? " with Windows' conversion" : "", pictures, decoder.Width(), decoder.Height(), seconds,
		       pictures / seconds, decoder.Failed() ? "; it FAILED" : "");
	}

	// A frame of the game, and what the plugin did in it.
	struct FrameCost
	{
		double milliseconds;
		std::string when;
	};

	// Plays some lines in real time, as a game does that makes 60 frames in a second.
	class LineMeasurement
	{
	public:
		explicit LineMeasurement(ClipPlayer& player) : player_(player), follower_(player, [] { return true; }) {}

		void Play(const std::string& line)
		{
			constexpr MediaTime kLength = FromMilliseconds(2500);
			constexpr MediaTime kUsualLead = FromMilliseconds(330);
			engine::Voice voice{};
			voice.key = ++lastKey_;
			strncpy_s(voice.name, line.c_str(), _TRUNCATE);
			const MediaTime listed = Now();
			MediaTime heard = 0;
			double inPositionAfterMs = -1;
			for (MediaTime now = listed; now - listed < kLength; now = Now())
			{
				if (!heard && now - listed > kUsualLead)
				{
					voice.state = engine::kGameSoundFlag_Playing;
					heard = now;
				}
				const std::string msAfter = std::to_string((now - listed) / kMillisecond) + " ms after ";
				RunFrame(now, voice, msAfter + line + " was listed");
				if (inPositionAfterMs < 0 && player_.Current() == Wide(line) && !player_.Changing())
					inPositionAfterMs = ToMilliseconds(Now() - listed);
				Sleep(kFrameMs);
			}
			printf("%s: in position %.0f ms after it was listed (heard after %.0f), %.1f ms out of step\n",
			       line.c_str(), inPositionAfterMs, ToMilliseconds(kUsualLead),
			       std::fabs(ToMilliseconds(player_.CurrentStart() - heard)));
		}

		void Tell()
		{
			constexpr size_t kShown = 8;
			double sum = 0;
			for (const FrameCost& frame : frames_)
				sum += frame.milliseconds;
			const auto costsMore = [](const FrameCost& one, const FrameCost& other) {
				return one.milliseconds > other.milliseconds;
			};
			std::sort(frames_.begin(), frames_.end(), costsMore);
			printf("a frame of the game loses %.2f ms on average; %d pictures shown, %d skipped to catch up\n",
			       sum / frames_.size(), player_.counts.shown, player_.counts.skipped);
			for (size_t i = 0; i < std::min(kShown, frames_.size()); ++i)
				printf("      %.1f ms: %s\n", frames_[i].milliseconds, frames_[i].when.c_str());
		}

	private:
		void RunFrame(MediaTime now, const engine::Voice& voice, const std::string& when)
		{
			DialogueState state;
			state.voices = &voice;
			state.voiceCount = 1;
			state.menuOpen = true;
			state.screenIsHere = true;
			follower_.Update(now, state);
			player_.Tick(now);
			const double milliseconds = ToMilliseconds(Now() - now);
			frames_.push_back({milliseconds, when + (player_.Changing() ? ", while he moves" : "")});
		}

		ClipPlayer& player_;
		DialogueFollower follower_;
		uint32_t lastKey_ = 0;
		std::vector<FrameCost> frames_;
	};

	// How long all threads of this program have worked so far.
	double ProcessorSeconds()
	{
		FILETIME created;
		FILETIME ended;
		FILETIME kernel;
		FILETIME user;
		GetProcessTimes(GetCurrentProcess(), &created, &ended, &kernel, &user);
		const auto seconds = [](const FILETIME& time) {
			return ToSeconds((static_cast<MediaTime>(time.dwHighDateTime) << 32) + time.dwLowDateTime);
		};
		return seconds(kernel) + seconds(user);
	}

	void RunIdle(ClipPlayer& player, MediaTime length)
	{
		for (const MediaTime begin = Now(); Now() - begin < length;)
		{
			player.Tick(Now());
			Sleep(kFrameMs / 2);
		}
	}

	void MeasureIdle(ClipPlayer& player)
	{
		constexpr MediaTime kLength = 10 * kSecond;
		player.Idle();
		RunIdle(player, 2 * kSecond);  // until he has come to rest
		const ClipPlayer::Counts before = player.counts;
		const double usedBefore = ProcessorSeconds();
		RunIdle(player, kLength);
		const double percent = (ProcessorSeconds() - usedBefore) / ToSeconds(kLength) * 100;
		printf("the idle takes %.0f %% of a processor core; %d pictures shown, %d skipped in %.0f s\n", percent,
		       player.counts.shown - before.shown, player.counts.skipped - before.skipped, ToSeconds(kLength));
	}
}

int wmain(int argc, wchar_t** argv)
{
	if (argc != 2)
	{
		printf("usage: measure_videos.exe <folder of his clips>\n");
		return 2;
	}
	StartMediaFoundation();
	ClipPlayer player;
	player.SetFolder(argv[1]);
	const std::wstring first = Wide(kLines[0]);
	if (!player.Library().Has(first))
	{
		printf("there is no clip %s in this folder\n", kLines[0]);
		return 1;
	}
	MeasureDecoding(player.Library().PathOf(first), false);
	MeasureDecoding(player.Library().PathOf(first), true);
	LineMeasurement lines(player);
	for (const char* line : kLines)
		lines.Play(line);
	lines.Tell();
	MeasureIdle(player);
	player.Reset();
	return 0;
}

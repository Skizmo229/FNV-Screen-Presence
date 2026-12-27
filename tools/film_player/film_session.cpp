// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Films what Mr. House's screen showed in a real session: "session" of film_player.cpp. The log says when the game
// listed each voice, when it could be heard and when it ended (screens/dialogue_follower.cpp writes that).
#include "engine/fallout_nv_1_4_0_525.h"
#include "engine/voices.h"
#include "film.h"
#include "scenes.h"
#include "screens/dialogue_follower.h"
#include "util/log.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

namespace
{
	// How much is filmed before the first line and after the last one. If it is the last one of the session: long
	// enough to see him go on with the idle.
	constexpr double kSecondsBefore = 3;
	constexpr double kSecondsAfter = 3;
	constexpr double kSecondsAfterSession = 11;

	// A line that he said in the session. The times are seconds of that day.
	struct SessionLine
	{
		std::string clip;
		double listedAt = 0;
		double heardAt = 0;  // 0 = never
		double endedAt = 0;
	};

	// Reads one line of the log, if it is about a voice, into the list.
	void ReadLogLine(const std::string& text, std::vector<SessionLine>& lines)
	{
		constexpr char kAboutVoice[] = "voice: ";
		int hours = 0;
		int minutes = 0;
		double seconds = 0;
		const size_t found = text.find(kAboutVoice);
		if (found == std::string::npos || sscanf(text.c_str(), "%d:%d:%lf", &hours, &minutes, &seconds) != 3)
			return;
		const double time = hours * 3600 + minutes * 60 + seconds;
		const std::string about = text.substr(found + strlen(kAboutVoice));
		if (!about.compare(0, 6, "heard "))  // "heard 350 ms after it was listed (state ...)"
		{
			if (!lines.empty())
				lines.back().heardAt = lines.back().listedAt + atof(about.c_str() + 6) / 1000;
		}
		else if (!about.compare(0, 5, "ended"))
		{
			if (!lines.empty())
				lines.back().endedAt = time;
		}
		else if (about.find(" listed (") != std::string::npos)  // "<name> listed (state ...)"
		{
			if (!lines.empty() && !lines.back().endedAt)
				lines.back().endedAt = time - ToSeconds(Film::kPictureTime);
			lines.push_back({about.substr(0, about.find(' ')), time});
		}
	}

	// All lines of a log, but not the last one if the log ends before it does.
	std::vector<SessionLine> ReadLog(const std::wstring& path)
	{
		std::vector<SessionLine> lines;
		std::ifstream log(path.c_str());
		for (std::string text; std::getline(log, text);)
			ReadLogLine(text, lines);
		if (!lines.empty() && !lines.back().endedAt)
			lines.pop_back();
		return lines;
	}

	// Plays the voices of the lines at their times, and films the screen.
	class FilmedSession
	{
	public:
		FilmedSession(ClipPlayer& player, const std::wstring& film, const std::vector<SessionLine>& lines) :
			player_(player), follower_(player, [] { return true; }), lines_(lines),
			film_(film, kClipWidth, kClipHeight, kFilmWidth), events_(film)
		{
		}

		void Run(double from, double to)
		{
			const int pictures = static_cast<int>(std::ceil((to - from) * Film::kPicturesPerSecond));
			for (int picture = 0; picture < pictures; ++picture)
			{
				second_ = static_cast<double>(picture) / Film::kPicturesPerSecond;
				const double time = from + second_;
				UpdateVoice(time);
				const MediaTime now = FromSeconds(time);
				follower_.Update(now, StateAt(time));
				TickWhenReady(player_, now);
				if (player_.Current() != shown_)
				{
					shown_ = player_.Current();
					events_.Add(second_, "shown", Narrow(shown_));
				}
				film_.Add(player_.Active() ? player_.Pixels() : player_.Library().Still().pixels);
			}
		}

	private:
		// Lets the voice of the current line begin and end.
		void UpdateVoice(double time)
		{
			if (current_ < lines_.size() && isListed_ && time >= lines_[current_].endedAt)
			{
				events_.Add(second_, "ended", lines_[current_].clip);
				isListed_ = false;
				++current_;
			}
			if (current_ == lines_.size())
				return;
			const SessionLine& line = lines_[current_];
			if (!isListed_ && time >= line.listedAt)
			{
				isListed_ = true;
				voice_ = {};
				voice_.key = static_cast<uint32_t>(current_ + 1);
				strncpy_s(voice_.name, line.clip.c_str(), _TRUNCATE);
				events_.Add(second_, "listed", line.clip);
			}
			if (isListed_ && !voice_.IsHeard() && line.heardAt && time >= line.heardAt)
			{
				voice_.state = engine::kGameSoundFlag_Playing;
				events_.Add(second_, "heard", line.clip);
			}
		}

		// The player walks in, talks to him, and the conversation ends with his last line.
		DialogueState StateAt(double time) const
		{
			DialogueState state;
			state.voices = &voice_;
			state.voiceCount = isListed_ ? 1 : 0;
			state.menuOpen = current_ < lines_.size() && time >= lines_[0].listedAt;
			state.screenIsHere = true;
			return state;
		}

		ClipPlayer& player_;
		DialogueFollower follower_;
		const std::vector<SessionLine>& lines_;
		Film film_;
		EventList events_;
		double second_ = 0;      // of the film
		size_t current_ = 0;     // of the lines: the one that is said, or comes next
		bool isListed_ = false;  // its voice is in the game's list
		engine::Voice voice_{};
		std::wstring shown_;
	};
}

int FilmSession(ClipPlayer& player, const std::wstring& film, const std::vector<std::wstring>& arguments)
{
	std::vector<SessionLine> lines = ReadLog(arguments[0]);
	const size_t first = arguments.size() > 1 ? _wtoi(arguments[1].c_str()) : 0;
	const size_t count = arguments.size() > 2 ? _wtoi(arguments[2].c_str()) : lines.size();
	if (first >= lines.size() || !count)
	{
		printf("there are %zu lines of his in this log\n", lines.size());
		return 1;
	}
	const size_t end = std::min(lines.size(), first + count);
	const double secondsAfter = end == lines.size() ? kSecondsAfterSession : kSecondsAfter;
	lines = std::vector<SessionLine>(lines.begin() + first, lines.begin() + end);
	if (player.Library().Still().pixels.empty())
	{
		printf("the folder lacks _portrait.bmp\n");
		return 1;
	}
	FilmedSession session(player, film, lines);
	session.Run(lines.front().listedAt - kSecondsBefore, lines.back().endedAt + secondsAfter);
	return 0;
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Films a conversation in which Mr. House may be interrupted: "conversation" of film_player.cpp. The player gets the
// same calls as from screens/dialogue_follower.cpp.
#include "film.h"
#include "scenes.h"
#include "util/log.h"

#include <algorithm>
#include <cstdio>
#include <cwchar>

namespace
{
	// So long he waits for another line after one was cut off, before he rests; as in dialogue_follower.cpp.
	constexpr double kNextLineComesWithinSeconds = 0.2;

	// If it isn't known how long the game takes until a voice is heard.
	constexpr int kShortestLeadMs = 100;

	class FilmedConversation
	{
	public:
		FilmedConversation(ClipPlayer& player, const std::wstring& film) :
			player_(player), film_(film, kClipWidth, kClipHeight, kFilmWidth), events_(film)
		{
			player_.onGlitch = [this] { events_.Add(film_.Seconds(), "crackle"); };
			player_.Idle();
		}

		~FilmedConversation() { player_.onGlitch = nullptr; }

		// One of the things that film_player.cpp lists. False if it isn't one of them.
		bool Do(const std::wstring& what)
		{
			const size_t colon = what.find(L':');
			const std::wstring verb = what.substr(0, colon);
			const std::wstring rest = colon == std::wstring::npos ? std::wstring() : what.substr(colon + 1);
			InterruptIfHeSpeaks();
			if (verb == L"idle")
				Run(_wtof(rest.c_str()));
			else if (verb == L"rest")
			{
				Run(kNextLineComesWithinSeconds);
				player_.Settle(now_);
			}
			else if (verb == L"say")
				Say(rest);
			else
				return false;
			return true;
		}

		double Seconds() const { return film_.Seconds(); }

	private:
		void Run(double seconds)
		{
			for (const MediaTime end = now_ + FromSeconds(seconds); now_ < end; now_ += Film::kPictureTime)
			{
				TickWhenReady(player_, now_);
				film_.Add(player_.Pixels());
			}
		}

		// The voice of a line is cut off if something comes before it is over.
		void InterruptIfHeSpeaks()
		{
			if (!speaks_)
				return;
			events_.Add(film_.Seconds(), "stop");
			player_.BreakOff(now_);
			speaks_ = false;
		}

		// what: <clip>, or <clip>:<seconds>
		void Say(const std::wstring& what)
		{
			const size_t colon = what.find(L':');
			const std::wstring clip = what.substr(0, colon);
			const double seconds = colon == std::wstring::npos ? 0 : _wtof(what.c_str() + colon + 1);
			events_.Add(film_.Seconds(), "chosen", Narrow(clip));
			player_.Cue(clip, now_);
			Run(std::max(kShortestLeadMs, player_.Library().LeadMs(clip)) / 1000.0);
			events_.Add(film_.Seconds(), "heard", Narrow(clip));
			player_.StartLine(clip, now_);
			speaks_ = seconds > 0;
			Run(speaks_ ? seconds : player_.Library().VoiceSeconds(clip));
			if (!speaks_)
				player_.Settle(now_);
		}

		ClipPlayer& player_;
		Film film_;
		EventList events_;
		MediaTime now_ = 0;
		bool speaks_ = false;  // a line that isn't over yet
	};
}

int FilmConversation(ClipPlayer& player, const std::wstring& film, const std::vector<std::wstring>& arguments)
{
	FilmedConversation conversation(player, film);
	for (const std::wstring& what : arguments)
	{
		if (!conversation.Do(what))
		{
			printf("he can't do this: %s\n", Narrow(what).c_str());
			return 2;
		}
	}
	printf("%.1f s, %d glitches\n", conversation.Seconds(), player.counts.glitches);
	return 0;
}

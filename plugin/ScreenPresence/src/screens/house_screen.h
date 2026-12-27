// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Mr. House's big screen in the penthouse (and in the basement and the securitron vault): a video for every line he
// says, and one of him waiting. HouseScreen joins the parts: the game's conversation decides what is played
// (dialogue_follower.h), the player decodes it (video/clip_player.h), and the result is put behind the curved glass and
// in the place of the picture that the game shows there (video_picture.h).
#pragma once

#include "../engine/game_data.h"
#include "../engine/voices.h"
#include "../glass/view_follower.h"
#include "../video/clip_player.h"
#include "dialogue_follower.h"
#include "video_picture.h"

#include <optional>
#include <string>

class HouseScreen
{
public:
	// Once per frame: follows the conversation. Only while AutoPlay is on.
	void Follow();

	// Once per frame, after that: the next picture of the video, if one is due.
	void Show();

	// Stops everything and gives the game its own picture back. why: for the log.
	void Leave(const char* why);

	// AutoPlay has been switched off.
	void StopFollowing();

	// For development: plays the next of his speeches, in turn, with his voice from AudioDir.
	void PlayNextSpeech();

	// Ends it, and goes back to the still picture.
	void StopSpeech();

private:
	void ReadClipFolder(bool talking);
	bool TakeScreen();
	int FindVoices(engine::Voice* voices, int count);
	void NoticeRoom(bool here);
	void LeaveIfAway(bool here, bool silent);
	std::optional<VideoPicture::Glass> GlassNow();
	void Restore(const char* why);
	static void PlayVoiceFile(const std::wstring& clip);

	ClipPlayer player_;
	engine::VoiceReader voices_{engine::kVoices_House};
	DialogueFollower follower_{player_, [this] { return TakeScreen(); }};
	VideoPicture picture_{"House"};
	crt_glass::ViewFollower viewFollower_;

	int gameFrames_ = 0;         // since the video began, for the log
	size_t nextSpeech_ = 0;
	bool wasTalking_ = false;
	bool clipsRead_ = false;
	bool wasHere_ = false;       // his screen was in the room and on, in the last frame
	bool toLeave_ = false;       // it was, and what plays on it has not been stopped yet
};

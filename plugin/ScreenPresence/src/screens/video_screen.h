// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Videos on other screens than Mr. House's big one: on his robot at Hoover Dam, on the screens in the dam's power
// plant, and later on Father Elijah's two in Dead Money. It works like house_screen.h: the same player, which follows
// the conversation in the same way, and the same way onto the screen (video_picture.h). Each VideoScreen has a folder
// of its own with its clips; as long as there are none in it, it does nothing.
//
// Several of them can want the same picture of the game: Mr. House's robot and the dam's screens do. They are never
// there at the same time. The one whose turn it is makes the others let go of the picture at once, see TakePicture().
#pragma once

#include "../engine/voices.h"
#include "../video/clip_player.h"
#include "../video/media_time.h"
#include "dialogue_follower.h"
#include "video_picture.h"

#include <cstdint>
#include <optional>
#include <vector>

// One such screen.
struct VideoScreenInfo
{
	const char* name;               // for the log
	const char* file;               // the game's picture on it
	const wchar_t* folderSetting;   // the setting that says where its clips are
	const char* voices;             // the folder of its voices, see engine::ReadVoices
	bool isRightHalf;               // the face is only the right half of that picture; the left one has to stay
	const char* damPart = nullptr;  // it is one of the dam's screens: the part of them that has to be lit
	const bool* isOn = nullptr;     // the setting that switches it on, if there is one
};

class VideoScreen
{
public:
	// info: has to stay as long as this object. There is no way to destroy one: the others know it.
	explicit VideoScreen(const VideoScreenInfo& info);
	VideoScreen(const VideoScreen&) = delete;
	VideoScreen& operator=(const VideoScreen&) = delete;

	// Once per frame.
	void Frame();

	// Stops everything and gives the game its own picture back. why: for the log.
	void Leave(const char* why);

private:
	static std::vector<VideoScreen*>& All();

	bool HasClips();
	void LookAround(MediaTime now);
	bool IsHisTurn() const;
	void TakePicture();
	void FollowDialogue(MediaTime now);
	int KeepVoicesWithClips(engine::Voice* voices, int count) const;
	void Show(MediaTime now);
	std::optional<VideoPicture::Glass> GlassNow() const;
	void* LitScreen() const;

	const VideoScreenInfo& info_;
	ClipPlayer player_;
	engine::VoiceReader voices_;
	DialogueFollower follower_;
	VideoPicture picture_;

	std::optional<bool> hasClips_;  // nothing: the folder hasn't been looked at yet
	bool isHere_ = false;           // the screen is where the player is, and it's its turn
	uint32_t robot_ = 0;            // the robot on whose screen he is; 0 = it isn't one
	MediaTime lookAt_ = 0;
	MediaTime hereAt_ = 0;          // when it was here last
};

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See video_screen.h.
#include "video_screen.h"

#include "../effects/picture_rolls.h"
#include "../engine/game_data.h"
#include "../engine/menus.h"
#include "../engine/references.h"
#include "../settings/config.h"
#include "../util/clock.h"
#include "../util/log.h"
#include "../util/paths.h"
#include "../video/playback.h"

#include <windows.h>

#include <cstring>
#include <string>

namespace
{
	constexpr MediaTime kBetweenLooks = FromMilliseconds(500);
	constexpr MediaTime kLeftBehindAfter = FromMilliseconds(3000);

	bool HasVideos(const std::wstring& folder)
	{
		WIN32_FIND_DATAW found;
		const HANDLE search = FindFirstFileW((folder + L"\\*.mp4").c_str(), &found);
		if (search == INVALID_HANDLE_VALUE)
			return false;
		FindClose(search);
		return true;
	}
}

VideoScreen::VideoScreen(const VideoScreenInfo& info) :
	info_(info),
	voices_(info.voices),
	follower_(player_, [this] { return isHere_ && StartMediaFoundation(); }),
	picture_(info.name, info.isRightHalf ? VideoPicture::Part::kRightHalf : VideoPicture::Part::kWhole)
{
	picture_.SetFile(info.file);
	All().push_back(this);
}

// Every one there is, for TakePicture().
std::vector<VideoScreen*>& VideoScreen::All()
{
	static std::vector<VideoScreen*> all;
	return all;
}

void VideoScreen::Frame()
{
	if (info_.isOn && !*info_.isOn)
	{
		Leave("switched off");
		return;
	}
	UseSettings(player_, [this] { return LitScreen(); });
	if (!HasClips())
		return;
	const MediaTime now = follower_.TimeAt(Now());
	LookAround(now);
	FollowDialogue(now);
	if (isHere_)
		hereAt_ = now;
	else if (now - hereAt_ > kLeftBehindAfter && player_.Active())
		Leave("left behind");
	if (player_.Active())
		Show(now);
}

// Looks into the folder the first time only: clips that are added later are found when the game starts again.
bool VideoScreen::HasClips()
{
	if (hasClips_)
		return *hasClips_;
	const std::wstring folder = FolderFromSettings(info_.folderSetting);
	hasClips_ = !folder.empty() && HasVideos(folder);
	if (*hasClips_)
	{
		Log("%s: clips in %s", info_.name, Narrow(folder).c_str());
		player_.SetFolder(folder);
	}
	return *hasClips_;
}

// Now and then: is the player where this screen is?
void VideoScreen::LookAround(MediaTime now)
{
	if (now < lookAt_)
		return;
	lookAt_ = now + kBetweenLooks;
	isHere_ = picture_.IsLoaded() && IsHisTurn();
	if (isHere_)
		TakePicture();
	robot_ = isHere_ && !info_.damPart ? g_pictureRolls.RobotShowing(info_.file) : 0;
}

// While Mr. House is lit on one of the dam's screens near the player, he is there and on no robot.
bool VideoScreen::IsHisTurn() const
{
	const bool isOnDamScreens = engine::NearestDamScreen(engine::kPart_DamHouse).IsHere();
	return isOnDamScreens == (info_.damPart != nullptr);
}

// The others that want the same picture of the game let go of it at once. If two of them put their own there in turn,
// each would take the other's for the game's, and in the end nobody would know the game's any more.
void VideoScreen::TakePicture()
{
	for (VideoScreen* other : All())
	{
		if (other == this || other->picture_.File() != picture_.File())
			continue;
		if (!other->isHere_ && !other->picture_.HasPicture() && !other->player_.Active())
			continue;
		other->isHere_ = false;
		other->lookAt_ = 0;
		other->Leave("it's the other one's turn");
	}
}

void VideoScreen::FollowDialogue(MediaTime now)
{
	engine::Voice voices[DialogueState::kMostVoices];
	DialogueState state;
	state.voices = voices;
	state.voiceCount = KeepVoicesWithClips(voices, voices_.Read(voices, DialogueState::kMostVoices));
	state.menuOpen = isHere_ && engine::InDialogue();
	state.screenIsHere = isHere_;
	state.gamePaused = engine::GamePaused();
	follower_.Update(now, state);
}

// Others may have their voices in the same folder, so only those count for which there is a clip. Moves them to the
// front and returns how many there are; a negative count stays.
int VideoScreen::KeepVoicesWithClips(engine::Voice* voices, int count) const
{
	if (count < 0)
		return count;
	int kept = 0;
	for (int i = 0; i < count; ++i)
	{
		const char* const name = voices[i].name;
		if (player_.Library().Has(std::wstring(name, name + strlen(name))))
			voices[kept++] = voices[i];
	}
	return kept;
}

void VideoScreen::Show(MediaTime now)
{
	const bool isNew = player_.Tick(now);
	if (player_.TakeFailure())
		Log("%s: a clip can't be played", info_.name);
	if (const char* why = picture_.Show(player_, isNew, GlassNow()))
		Leave(why);
}

// Only a robot's screen gets the curved glass: on the walls of the dam the picture lies on the glass in another way.
std::optional<VideoPicture::Glass> VideoScreen::GlassNow() const
{
	if (info_.damPart || info_.isRightHalf || !crt_glass::LookOf(crt_glass::kRobotScreen).ChangesPicture())
		return std::nullopt;
	crt_glass::View view;
	if (robot_)
		g_pictureRolls.RollInDrawing(robot_, NowSeconds(), view);
	return VideoPicture::Glass{crt_glass::kRobotScreen, view};
}

// The screen of the dam on which he is now, for the crackle of a glitch; null if this isn't one of them.
void* VideoScreen::LitScreen() const
{
	return info_.damPart ? engine::FormById(engine::NearestDamScreen(info_.damPart).id) : nullptr;
}

void VideoScreen::Leave(const char* why)
{
	follower_.Reset();
	if (!picture_.HasPicture() && !player_.Active())
		return;
	Log("%s: %s; %d frames shown, %d skipped", info_.name, why, player_.counts.shown, player_.counts.skipped);
	player_.Reset();
	picture_.Free();
	picture_.ResetCounters();
	player_.counts = {};
}

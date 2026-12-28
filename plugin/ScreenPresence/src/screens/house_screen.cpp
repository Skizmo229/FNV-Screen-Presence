// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See house_screen.h.
#include "house_screen.h"

#include "../effects/picture_rolls.h"
#include "../engine/menus.h"
#include "../engine/player_view.h"
#include "../engine/references.h"
#include "../settings/config.h"
#include "../util/clock.h"
#include "../util/log.h"
#include "../video/playback.h"

#include <mmsystem.h>

namespace
{
	// The object of the game that is his screen here; null if there is none.
	void* ScreenHere(uint32_t* id = nullptr)
	{
		const engine::Nearest nearest = engine::NearestOf(engine::kHouseScreens);
		if (!nearest.IsHere())
			return nullptr;
		if (id)
			*id = nearest.id;
		return engine::FormById(nearest.id);
	}

	void StopVoiceFile()
	{
		PlaySoundW(nullptr, nullptr, 0);
	}
}

void HouseScreen::Follow()
{
	picture_.SetFile(g_config.textureName);
	UseSettings(player_, [] { return ScreenHere(); });
	DialogueState state;
	state.menuOpen = engine::InDialogue();
	ReadClipFolder(state.menuOpen);
	engine::Voice voices[DialogueState::kMostVoices];
	state.voices = voices;
	state.voiceCount = FindVoices(voices, DialogueState::kMostVoices);
	state.screenIsHere = engine::HouseScreenIsOn();
	NoticeRoom(state.screenIsHere);
	state.gamePaused = engine::GamePaused();
	follower_.Update(follower_.TimeAt(Now()), state);
	LeaveIfAway(state.screenIsHere, state.voiceCount == 0 && !state.menuOpen);
}

// Whether his screen can show a video now. If so, a line that was played by key ends.
bool HouseScreen::TakeScreen()
{
	if (!picture_.IsLoaded() || !StartMediaFoundation())
		return false;
	StopVoiceFile();
	return true;
}

// At the beginning of every conversation, so that new clips are found without starting the game again.
void HouseScreen::ReadClipFolder(bool talking)
{
	if ((talking && !wasTalking_) || !clipsRead_)
	{
		player_.SetFolder(g_config.clipFolder);
		clipsRead_ = true;
	}
	wasTalking_ = talking;
}

// How many voices of his the game is playing or about to play; negative if its list can't be read now.
int HouseScreen::FindVoices(engine::Voice* voices, int count)
{
	const bool withLocks = voices_.UsesLocks();
	const int found = voices_.Read(voices, count);
	if (voices_.FailedReads() == engine::VoiceReader::kPatience)
		Log("voice: can't read the game's sound list (%s)",
		    withLocks ? "locks never free; reading without them" : "giving no video");
	return found;
}

void HouseScreen::NoticeRoom(bool here)
{
	if (here != wasHere_)
		Log(here ? "room: House's screen is here and on" : "room: no House screen here, or it's off");
	wasHere_ = here;
}

// The player has left, or his screen was switched off: stop, once nobody is talking.
void HouseScreen::LeaveIfAway(bool here, bool silent)
{
	if (here)
	{
		toLeave_ = true;
		return;
	}
	if (!toLeave_ || !silent)
		return;
	toLeave_ = false;
	follower_.Reset();
	if (player_.Active())
		Restore("his screen is off or left behind");
}

void HouseScreen::Show()
{
	if (!player_.Active())
		return;
	++gameFrames_;
	const bool isNew = player_.Tick(follower_.TimeAt(Now()));
	if (player_.TakeFailure())
		Notify("Screen Presence: couldn't play that clip (see ScreenPresence.log)");
	if (const char* why = picture_.Show(player_, isNew, GlassNow()))
		Restore(why);
}

// The curved glass as the player sees it now: its light follows them, and a rolling picture rolls behind it.
std::optional<VideoPicture::Glass> HouseScreen::GlassNow()
{
	if (!crt_glass::LookOf(crt_glass::kBigScreen).ChangesPicture())
		return std::nullopt;
	crt_glass::View view;
	uint32_t id = 0;
	if (void* screen = ScreenHere(&id))
	{
		if (g_config.glassFollows && !engine::GlassAngles(screen, true, view.fromRight, view.fromAbove))
			view = {};  // seen from the front
		g_pictureRolls.RollInDrawing(id, NowSeconds(), view);
	}
	VideoPicture::Glass glass{crt_glass::kBigScreen};
	if (viewFollower_.Follow(view, NowSeconds()))
		glass.newView = viewFollower_.Current();
	return glass;
}

void HouseScreen::Leave(const char* why)
{
	follower_.Reset();
	if (player_.Active())
		Restore(why);
}

void HouseScreen::StopFollowing()
{
	Leave("switched off");
}

void HouseScreen::Restore(const char* why)
{
	StopVoiceFile();
	player_.Reset();
	picture_.GiveBack();
	viewFollower_ = crt_glass::ViewFollower{};
	if (picture_.HasPicture())
		Log("stats: %s  shown %d frames, skipped %d late, over %d game frames; upload avg %.2f ms", why,
		    player_.counts.shown, player_.counts.skipped, gameFrames_, picture_.AverageUploadMs());
	gameFrames_ = 0;
	player_.counts = {};
	picture_.ResetCounters();
}

void HouseScreen::PlayNextSpeech()
{
	picture_.SetFile(g_config.textureName);  // without AutoPlay, Follow() isn't called
	if (!picture_.IsLoaded())
	{
		Notify("Screen Presence: House's screen isn't loaded here. Go to the Lucky 38 penthouse.");
		return;
	}
	player_.SetFolder(g_config.clipFolder);
	const auto& speeches = player_.Library().Speeches();
	if (speeches.empty())
	{
		Notify("Screen Presence: no .mp4 clips in ClipDir (see ScreenPresence.ini)");
		return;
	}
	if (!StartMediaFoundation())
		return;
	const size_t speech = nextSpeech_++ % speeches.size();
	player_.onLine = PlayVoiceFile;
	player_.tuning.videoDelayMs = g_config.videoDelayMs;
	player_.Play(speeches[speech]);
	Notify("Screen Presence: speech %zu/%zu", speech + 1, speeches.size());
}

void HouseScreen::StopSpeech()
{
	if (!player_.Active())
		return;
	StopVoiceFile();
	player_.Stop();
}

void HouseScreen::PlayVoiceFile(const std::wstring& clip)
{
	if (g_config.audioFolder.empty())
		return;
	const std::wstring file = g_config.audioFolder + L"\\" + clip + L".wav";
	if (GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES)
		PlaySoundW(file.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
	else
		Log("audio: no %s", Narrow(file).c_str());
}

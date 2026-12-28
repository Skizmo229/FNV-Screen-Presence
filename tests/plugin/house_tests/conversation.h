// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// A conversation with Mr. House without the game, for the tests in this folder. The voices are made up
// (made_up_game/audio.h); the player of his videos and what keeps it in step with the voices are the plugin's own
// (video/clip_player.h, screens/dialogue_follower.h). Only the clips are real: they come from the workspace.
//
// A test says what happens in the game, lets some time go by, and asks what is on his screen:
//
//     Conversation talk(clips);
//     talk.Say(kFirstLine, 0.35);          // the game lists his voice, and 0.35 s later it can be heard
//     talk.Run(0.3);
//     Check(talk.Shows(kFirstLine) && talk.InStep(), "his line starts with its voice");
//
// Time only goes by in Run() and its relatives. It is counted in frames of the game, and each one waits until all
// threads are done, so what comes out doesn't depend on how fast the computer is.
#pragma once

#include "made_up_game/audio.h"
#include "screens/dialogue_follower.h"
#include "video/clip_player.h"

#include <functional>
#include <string>

// Lines of his, by the names of their voice files as the game writes them. What is said about them comes from the lists
// beside the clips (video/clip_library.h).

// A speech of three lines. He doesn't say them in the order of their numbers.
constexpr const char* kFirstLine = "VDialogueM_VDialogueMrHous_00116B56_4";
constexpr const char* kSecondLine = "VDialogueM_VDialogueMrHous_00116B56_1";
constexpr const char* kThirdLine = "VDialogueM_VDialogueMrHous_00116B56_3";

// A speech of one line. Its video begins with his eyes shut, and it takes a second until its voice is heard.
constexpr const char* kLineWithShutEyes = "VDialogueM_VDialogueMrHous_00116B4F_2";

// The question with which he goes back to his topics. Its video begins in the middle of a nod, and with his eyes shut.
constexpr const char* kLineWithANod = "VDialogueMrHouse_GREETING_0011D995_1";

// The name of a line's clip: that of its voice file, in lower case.
std::wstring ClipOf(const std::string& line);

// There can only be one at a time, because the game has only one audio manager.
class Conversation
{
public:
	explicit Conversation(const std::wstring& clipFolder);
	~Conversation();
	Conversation(const Conversation&) = delete;
	Conversation& operator=(const Conversation&) = delete;

	// How things are in the game. A test may change them at any time.
	bool menuOpen = true;      // the player is in a conversation
	bool screenWorks = true;   // his screen is loaded and can show a video
	bool inHisRoom = false;    // the player is where the screen is
	bool gamePaused = false;

	made_up_game::AudioManager audio;  // it always plays a hum and a voice of Victor's, too
	ClipPlayer player;                 // its glitches are switched off here: only jumps_test.cpp wants them
	DialogueFollower follower;

	// Lets time go by, in frames of a game that makes 60 in a second. afterFrame: called after each of them, to look
	// at what is on the screen.
	void Run(double seconds, const std::function<void()>& afterFrame = {});
	void RunFrame();
	static constexpr double kFrameSeconds = 0.0166667;

	// The game doesn't get to run for so long, as when the player looks at another window.
	void StandStill(double seconds);

	// The game lists his voice for a line, but it isn't heard yet.
	void Announce(const std::string& line);

	// It is heard from now on.
	void StartVoice();

	// Both, so many seconds one after the other.
	void Say(const std::string& line, double leadSeconds);

	// His voice stops, because the line is over or was skipped.
	void EndVoice();

	// The game is paused while he speaks, and goes on.
	void PauseVoice();
	void ResumeVoice();

	// How a scene can begin: nobody has talked to him yet, and his idle plays.
	void BeginWithHimWaiting();

	// Or he has just said this line, which was cut short, and rests in its own loop.
	void BeginWithHimResting(const std::string& line);

	// How long the voice of a line is, and how long it takes until it is heard. From the lists beside the clips.
	double VoiceSeconds(const std::string& line) const;
	double LeadSeconds(const std::string& line) const;

	// What is on his screen: the clip of this line; the rest that belongs to it, or to any line; his idle.
	bool Shows(const std::string& line) const;
	bool ShowsRestOf(const std::string& line) const;
	bool ShowsAnyRest() const;
	bool ShowsIdle() const;

	// How many glitches there have been.
	int Glitches() const { return player.counts.glitches; }

	// How far the clip that plays is ahead of the last voice or behind it, in milliseconds.
	double MsOutOfStep() const;

	// Whether that is so little that nobody can see it: less than about one picture of the video.
	bool InStep() const { return MsOutOfStep() < kMostMsOutOfStep; }
	static constexpr double kMostMsOutOfStep = 40;

private:
	static constexpr MediaTime kFrame = 166'667;

	MediaTime now_ = kSecond;
	made_up_game::PlayingSound* voice_ = nullptr;  // his, while there is one
	MediaTime voiceBegan_ = 0;  // in the time of the player, which stands still in pauses
};

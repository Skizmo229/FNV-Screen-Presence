// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See conversation.h.
#include "conversation.h"

#include "engine/game_data.h"
#include "engine/voices.h"

#include <cctype>
#include <cmath>

namespace
{
	using made_up_game::VoiceState;

	constexpr char kHisFolder[] = "CreatureUniqueMrHouse";

	constexpr int kMostVoices = 8;
}

std::wstring ClipOf(const std::string& line)
{
	std::wstring clip;
	for (char letter : line)
		clip += static_cast<wchar_t>(std::tolower(letter));
	return clip;
}

Conversation::Conversation(const std::wstring& clipFolder) : follower(player, [this] { return screenWorks; })
{
	audio.Start("Data\\Sound\\fx\\amb\\hum.wav", VoiceState::kListed);
	audio.Start(made_up_game::VoicePath("CreatureVictor", "x_00116B56_4"), VoiceState::kListed);
	player.SetFolder(clipFolder);
	player.tuning.hideJumps = false;
}

Conversation::~Conversation()
{
	player.Reset();
}

void Conversation::Run(double seconds, const std::function<void()>& afterFrame)
{
	for (const MediaTime end = now_ + FromSeconds(seconds); now_ < end;)
	{
		RunFrame();
		if (afterFrame)
			afterFrame();
	}
}

void Conversation::RunFrame()
{
	const MediaTime time = follower.TimeAt(now_);
	engine::VoiceReader voicesOfHouse(engine::kVoices_House);
	engine::Voice list[kMostVoices];
	DialogueState state;
	state.voices = list;
	state.voiceCount = voicesOfHouse.Read(list, kMostVoices);
	state.menuOpen = menuOpen;
	state.screenIsHere = inHisRoom;
	state.gamePaused = gamePaused;
	follower.Update(time, state);
	while (!player.Ready())
		Sleep(1);
	player.Tick(time);
	now_ += kFrame;
}

void Conversation::StandStill(double seconds)
{
	now_ += FromSeconds(seconds);
}

void Conversation::Announce(const std::string& line)
{
	voice_ = audio.Start(made_up_game::VoicePath(kHisFolder, line), VoiceState::kListed);
}

void Conversation::StartVoice()
{
	voice_->SetState(VoiceState::kHeard);
	voiceBegan_ = follower.TimeAt(now_);
}

void Conversation::Say(const std::string& line, double leadSeconds)
{
	Announce(line);
	Run(leadSeconds);
	StartVoice();
}

void Conversation::EndVoice()
{
	audio.End(voice_);
}

void Conversation::PauseVoice()
{
	voice_->SetState(VoiceState::kPaused);
}

void Conversation::ResumeVoice()
{
	voice_->SetState(VoiceState::kHeard);
}

void Conversation::BeginWithHimWaiting()
{
	inHisRoom = true;
	Run(1);
	inHisRoom = false;
}

void Conversation::BeginWithHimResting(const std::string& line)
{
	constexpr double kUntilHeIsStill = 4;
	Say(line, LeadSeconds(line));
	EndVoice();
	Run(kUntilHeIsStill);
}

double Conversation::VoiceSeconds(const std::string& line) const
{
	return player.Library().VoiceSeconds(ClipOf(line));
}

double Conversation::LeadSeconds(const std::string& line) const
{
	return player.Library().LeadMs(ClipOf(line)) / 1000.0;
}

bool Conversation::Shows(const std::string& line) const
{
	return player.Current() == ClipOf(line);
}

bool Conversation::ShowsRestOf(const std::string& line) const
{
	return player.Current() == ClipOf(line) + L"_rest";
}

bool Conversation::ShowsAnyRest() const
{
	return player.Current().find(L"_rest") != std::wstring::npos;
}

bool Conversation::ShowsIdle() const
{
	return player.Current() == ClipLibrary::kIdle;
}

double Conversation::MsOutOfStep() const
{
	return std::fabs(ToMilliseconds(player.CurrentStart() - voiceBegan_));
}

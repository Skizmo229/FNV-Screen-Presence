// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The kinds of films that film_player.exe makes; the top of film_player.cpp says what each one shows. The player has
// read its clips and has its settings; every function returns the exit code of the program.
#pragma once

#include "video/clip_player.h"

#include <string>
#include <vector>

int FilmEnding(ClipPlayer& player, const std::wstring& film, const std::vector<std::wstring>& arguments);
int FilmConversation(ClipPlayer& player, const std::wstring& film, const std::vector<std::wstring>& arguments);
int FilmSession(ClipPlayer& player, const std::wstring& film, const std::vector<std::wstring>& arguments);

// Moves the player on to that time, once its threads have done what they can: so a film doesn't depend on how fast the
// computer is.
void TickWhenReady(ClipPlayer& player, MediaTime now);

// The size of the clips, and of the film of the whole picture.
constexpr int kClipWidth = 1728;
constexpr int kClipHeight = 1080;
constexpr int kFilmWidth = kClipWidth / 2;

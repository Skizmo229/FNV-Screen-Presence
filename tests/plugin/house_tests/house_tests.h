// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The tests of Mr. House's videos. Each one is a list of scenes: a function that lets a conversation happen
// (conversation.h) and checks what is on his screen. To add one, write such a function and call it at the end of its
// file.
#pragma once

#include <string>

// His videos keep step with his voice, whatever the player and the game do: lines that follow each other, are skipped,
// start late or early, have no video, or are paused.
void TestLines(const std::wstring& clips);

// When he is interrupted, a short glitch hides the jump from one video to the next (video/jump_glitch.h), but only if
// there is no time to move him there.
void TestJumps(const std::wstring& clips);

// What his screen shows while nobody talks to him: his last picture after the player has left, and his idle where the
// player can see him. From one to the next there is never a jump.
void TestWaits(const std::wstring& clips);

// Folders of clips that lack something, or in which not all is alike: nothing hangs or breaks. smallerClips: a folder
// whose clips have smaller pictures.
void TestFolders(const std::wstring& clips, const std::wstring& smallerClips);

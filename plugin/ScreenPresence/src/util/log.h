// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// ScreenPresence.log in the game's folder, and messages in the corner of the game's display. Any thread may write to
// the log; messages are for the game's own thread.
#pragma once

#include <cstdio>
#include <string>

// Where Log() writes to; nothing is written while it is null.
extern FILE* g_logFile;

// Begins a new log. What was in that file is gone.
void OpenLog(const std::wstring& path);

// Writes a line with the time of day in front of it. Used like printf.
void Log(const char* format, ...);

// Shows a message in the corner of the game's display, and writes it to the log. Used like printf.
void Notify(const char* format, ...);

// The same text in UTF-8, for the log.
std::string Narrow(const std::wstring& text);

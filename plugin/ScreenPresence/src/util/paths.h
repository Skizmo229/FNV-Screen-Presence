// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Where the plugin's own files are.
#pragma once

#include <windows.h>

#include <string>

// This DLL; null in the test programs.
extern HMODULE g_module;

// The tests set this to use a settings file of their own.
extern std::wstring g_otherSettingsFile;

// The folder of a module, without a backslash at its end; null = the program's.
std::wstring FolderOf(HMODULE module);

// The folder of this DLL: Data\NVSE\Plugins.
std::wstring PluginFolder();

// ScreenPresence.ini.
std::wstring SettingsFile();

// A folder that the settings name. One without a drive is meant from the game's Data folder on, so that the mod finds
// its videos wherever it is installed, also in a mod manager. Empty if the setting is.
std::wstring FolderFromSettings(const wchar_t* key);

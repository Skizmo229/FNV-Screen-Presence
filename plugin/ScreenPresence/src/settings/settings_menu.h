// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The settings menu in the game: the page "Screen Presence" under Mod Configuration in the pause menu. MCM Extender
// shows it from MCM\ScreenPresence.json and keeps its values in Config\ScreenPresenceMenu.ini, which it writes when the
// pause menu closes; for the settings that are to be seen or heard at once, a script of ours (menu_scripts\) has it do
// that right after a change. It writes that file as a whole, so it can't be ScreenPresence.ini, which has comments.
// Both files of the menu are made by "sp.py menu" (tools/screenpresence/packaging/menu.py).
//
// ScreenPresence.ini stays the one place where the settings are. When the game starts, the menu's file gets what the
// ini says; what is changed in the menu is written into the ini, only the value itself. The names are the same in both.
#pragma once

#include <windows.h>

#include <map>
#include <string>
#include <vector>

class SettingsMenu
{
public:
	// When the plugin is loaded, before MCM Extender reads its file. settingsFile: ScreenPresence.ini; valuesFile: the
	// menu's.
	void Open(const std::wstring& settingsFile, const std::wstring& valuesFile);

	// Once per frame; now in seconds. isOpen: the menu may be open, so somebody may be waiting for it. The names of the
	// settings that have been changed in the menu since the last time; they are in ScreenPresence.ini by then.
	std::vector<std::wstring> TakeChanges(double now, bool isOpen = false);

	// Whether the siren or its volume has been chosen in the menu since the last time, also if it is the same as before.
	bool TakeSirenChoice();

private:
	struct IgnoringCase
	{
		bool operator()(const std::wstring& a, const std::wstring& b) const;
	};
	using Values = std::map<std::wstring, std::wstring, IgnoringCase>;  // by the name of the setting

	bool ReadTimeWritten(FILETIME& time) const;
	std::wstring ReadSetting(const std::wstring& key) const;
	Values ReadValues() const;
	int ReadSirenChoices() const;
	bool WriteSetting(const std::wstring& key, const std::wstring& menuValue) const;

	std::wstring settingsFile_;
	std::wstring valuesFile_;    // empty: there's no menu
	Values known_;               // what the menu's file said when it was last read
	FILETIME timeWritten_ = {};  // of the menu's file, then
	double lookAt_ = 0;
	int sirenChoices_ = 0;       // how often it has been chosen, ever
	bool isSirenChosen_ = false;
};

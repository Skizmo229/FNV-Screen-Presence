// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See paths.h.
#include "paths.h"

HMODULE g_module = nullptr;
std::wstring g_otherSettingsFile;

namespace
{
	constexpr DWORD kLongestPath = 1024;

	// Whether a path names a drive or a share, so that it stands on its own.
	bool IsComplete(const wchar_t* path)
	{
		return path[1] == L':' || (path[0] == L'\\' && path[1] == L'\\');
	}
}

std::wstring FolderOf(HMODULE module)
{
	wchar_t path[MAX_PATH];
	GetModuleFileNameW(module, path, MAX_PATH);
	const std::wstring file(path);
	return file.substr(0, file.find_last_of(L"\\/"));
}

std::wstring PluginFolder()
{
	return FolderOf(g_module);
}

std::wstring SettingsFile()
{
	return g_otherSettingsFile.empty() ? PluginFolder() + L"\\ScreenPresence.ini" : g_otherSettingsFile;
}

std::wstring FolderFromSettings(const wchar_t* key)
{
	wchar_t folder[kLongestPath];
	GetPrivateProfileStringW(L"ScreenPresence", key, L"", folder, kLongestPath, SettingsFile().c_str());
	if (!folder[0] || IsComplete(folder))
		return folder;
	wchar_t full[kLongestPath];
	const std::wstring fromData = PluginFolder() + L"\\..\\..\\" + folder;
	const DWORD length = GetFullPathNameW(fromData.c_str(), kLongestPath, full, nullptr);
	return length && length < kLongestPath ? full : folder;
}

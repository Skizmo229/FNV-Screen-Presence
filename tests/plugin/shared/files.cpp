// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See files.h.
#include "files.h"

#include "util/paths.h"

#include <windows.h>

#include <cstdio>

namespace
{
	constexpr const wchar_t* kSection = L"ScreenPresence";
	constexpr DWORD kLongestValue = 1024;
}

std::string ReadText(const std::wstring& path)
{
	std::string text;
	FILE* file = _wfopen(path.c_str(), L"rb");
	if (!file)
		return text;
	char part[4096];
	size_t count;
	while ((count = fread(part, 1, sizeof(part), file)) > 0)
		text.append(part, count);
	fclose(file);
	return text;
}

void WriteText(const std::wstring& path, const std::string& text)
{
	FILE* file = _wfopen(path.c_str(), L"wb");
	if (!file)
		return;
	fwrite(text.data(), 1, text.size(), file);
	fclose(file);
}

std::wstring TestFolder()
{
	wchar_t folder[MAX_PATH];
	GetCurrentDirectoryW(MAX_PATH, folder);
	return folder;
}

std::wstring BesideProgram(const std::wstring& name)
{
	return FolderOf(nullptr) + L"\\" + name;
}

std::wstring FolderWithoutVideos()
{
	const std::wstring folder = TestFolder() + L"\\no_videos";
	CreateDirectoryW(folder.c_str(), nullptr);
	return folder;
}

std::wstring DeliveredSettings()
{
	return BesideProgram(L"..\\ScreenPresence.ini");
}

std::wstring DeliveredMenuValues()
{
	return BesideProgram(L"..\\Config\\ScreenPresenceMenu.ini");
}

OwnSettings::OwnSettings(const std::wstring& original, const std::wstring& name) : path_(TestFolder() + L"\\" + name)
{
	WriteText(path_, ReadText(original));
	g_otherSettingsFile = path_;
}

OwnSettings::~OwnSettings()
{
	g_otherSettingsFile.clear();
}

std::wstring OwnSettings::Get(const wchar_t* key) const
{
	wchar_t value[kLongestValue];
	GetPrivateProfileStringW(kSection, key, L"", value, kLongestValue, path_.c_str());
	return value;
}

void OwnSettings::Set(const wchar_t* key, const std::wstring& value)
{
	WritePrivateProfileStringW(kSection, key, value.c_str(), path_.c_str());
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See settings_menu.h. All settings in the menu are whole numbers, but MCM Extender writes them as 70.000000. One of
// them isn't the same in both files: in the menu, SirenSounds is a place in a list, where 0 is the first siren; in the
// ini it's one or more of the digits 1 to 8.
#include "settings_menu.h"

#include "../util/log.h"

#include <cmath>
#include <cwchar>
#include <optional>

namespace
{
	constexpr wchar_t kSection[] = L"ScreenPresence";  // of both files
	constexpr wchar_t kSirenKey[] = L"SirenSounds";
	constexpr wchar_t kSirens[] = L"12345678";
	constexpr int kSirenCount = 8;

	constexpr wchar_t kMenuSection[] = L"Menu";  // of the menu's file: what isn't a setting

	constexpr double kLookEverySeconds = 0.5;
	constexpr double kLookEverySecondsWhileOpen = 0.1;
	constexpr double kMostNumber = 1e6;     // more isn't a value of any setting
	constexpr DWORD kLongestValue = 64;     // in characters
	constexpr DWORD kLongestSection = 16384;

	bool IsSiren(const std::wstring& key)
	{
		return _wcsicmp(key.c_str(), kSirenKey) == 0;
	}

	std::optional<int> ToNumber(const std::wstring& text)
	{
		wchar_t* end = nullptr;
		const double number = wcstod(text.c_str(), &end);
		if (text.empty() || *end || !(fabs(number) < kMostNumber))
			return std::nullopt;
		return static_cast<int>(floor(number + 0.5));
	}

	bool IsSameValue(const std::wstring& a, const std::wstring& b)
	{
		const std::optional<int> numberA = ToNumber(a);
		const std::optional<int> numberB = ToNumber(b);
		return numberA && numberB ? *numberA == *numberB : a == b;
	}

	// What the menu's file has to say for that value of the ini; empty if there's nothing that fits.
	std::wstring ToMenuValue(const std::wstring& key, const std::wstring& setting)
	{
		if (IsSiren(key))
		{
			const size_t first = setting.find_first_of(kSirens);
			return first == std::wstring::npos ? L"" : std::to_wstring(setting[first] - kSirens[0]);
		}
		const std::optional<int> number = ToNumber(setting);
		return number ? std::to_wstring(*number) : L"";
	}

	// And the other way round.
	std::wstring ToSetting(const std::wstring& key, const std::wstring& menuValue)
	{
		const std::optional<int> number = ToNumber(menuValue);
		if (!number)
			return L"";
		if (!IsSiren(key))
			return std::to_wstring(*number);
		return *number >= 0 && *number < kSirenCount ? std::to_wstring(*number + 1) : L"";
	}

	std::wstring WithoutSpaces(const std::wstring& text)
	{
		const size_t first = text.find_first_not_of(L" \t");
		const size_t last = text.find_last_not_of(L" \t");
		return first == std::wstring::npos ? std::wstring() : text.substr(first, last - first + 1);
	}
}

void SettingsMenu::Open(const std::wstring& settingsFile, const std::wstring& valuesFile)
{
	*this = SettingsMenu{};
	settingsFile_ = settingsFile;
	wchar_t fullPath[MAX_PATH];
	const DWORD length = GetFullPathNameW(valuesFile.c_str(), MAX_PATH, fullPath, nullptr);
	if (!length || length >= MAX_PATH)
		return;
	valuesFile_ = fullPath;
	if (!ReadTimeWritten(timeWritten_))
	{
		Log("menu: no Config\\ScreenPresenceMenu.ini");  // MCM Extender makes one when something is changed
		return;
	}
	int updated = 0;
	for (const auto& [key, value] : ReadValues())
	{
		const std::wstring wanted = ToMenuValue(key, ReadSetting(key));
		if (wanted.empty() || IsSameValue(wanted, value))
		{
			known_[key] = value;
			continue;
		}
		known_[key] = wanted;
		if (WritePrivateProfileStringW(kSection, key.c_str(), wanted.c_str(), valuesFile_.c_str()))
		{
			++updated;
			continue;
		}
		const DWORD error = GetLastError();
		Log("menu: %s can't be written (error %lu): the menu shows an older value", Narrow(valuesFile_).c_str(), error);
	}
	sirenChoices_ = ReadSirenChoices();
	ReadTimeWritten(timeWritten_);
	Log("menu: %zu settings, %d brought up to date from ScreenPresence.ini", known_.size(), updated);
}

std::vector<std::wstring> SettingsMenu::TakeChanges(double now, bool isOpen)
{
	std::vector<std::wstring> changed;
	if (valuesFile_.empty() || now < lookAt_)
		return changed;
	lookAt_ = now + (isOpen ? kLookEverySecondsWhileOpen : kLookEverySeconds);
	FILETIME time;
	if (!ReadTimeWritten(time) || CompareFileTime(&time, &timeWritten_) == 0)
		return changed;
	timeWritten_ = time;
	for (const auto& [key, value] : ReadValues())
	{
		const auto known = known_.find(key);
		if (known != known_.end() && IsSameValue(known->second, value))
			continue;
		known_[key] = value;
		if (WriteSetting(key, value))
			changed.push_back(key);
	}
	const int sirenChoices = ReadSirenChoices();
	isSirenChosen_ = isSirenChosen_ || sirenChoices != sirenChoices_;
	sirenChoices_ = sirenChoices;
	return changed;
}

bool SettingsMenu::TakeSirenChoice()
{
	const bool isChosen = isSirenChosen_;
	isSirenChosen_ = false;
	return isChosen;
}

// Writes what the menu says into ScreenPresence.ini. False if it says so already, or if it can't be written.
bool SettingsMenu::WriteSetting(const std::wstring& key, const std::wstring& menuValue) const
{
	const std::wstring wanted = ToSetting(key, menuValue);
	const std::wstring before = ReadSetting(key);
	if (wanted.empty() || wanted == before)
		return false;
	if (!WritePrivateProfileStringW(kSection, key.c_str(), wanted.c_str(), settingsFile_.c_str()))
	{
		const DWORD error = GetLastError();
		Log("menu: ScreenPresence.ini can't be written (error %lu): %s stays %s", error, Narrow(key).c_str(),
		    Narrow(before).c_str());
		return false;
	}
	Log("menu: %s: %s -> %s", Narrow(key).c_str(), Narrow(before).c_str(), Narrow(wanted).c_str());
	return true;
}

bool SettingsMenu::ReadTimeWritten(FILETIME& time) const
{
	WIN32_FILE_ATTRIBUTE_DATA attributes;
	if (!GetFileAttributesExW(valuesFile_.c_str(), GetFileExInfoStandard, &attributes))
		return false;
	time = attributes.ftLastWriteTime;
	return true;
}

std::wstring SettingsMenu::ReadSetting(const std::wstring& key) const
{
	wchar_t value[kLongestValue];
	GetPrivateProfileStringW(kSection, key.c_str(), L"", value, kLongestValue, settingsFile_.c_str());
	return value;
}

// menu_scripts\OnSiren.gek counts them.
int SettingsMenu::ReadSirenChoices() const
{
	return static_cast<int>(GetPrivateProfileIntW(kMenuSection, L"SirenChosen", 0, valuesFile_.c_str()));
}

// All values in the menu's file.
SettingsMenu::Values SettingsMenu::ReadValues() const
{
	Values values;
	std::vector<wchar_t> section(kLongestSection);
	GetPrivateProfileSectionW(kSection, section.data(), kLongestSection, valuesFile_.c_str());
	// one line after the other, each ended by a zero; an empty one is the end
	for (const wchar_t* next = section.data(); *next; next += wcslen(next) + 1)
	{
		const std::wstring line = next;
		const size_t equals = line.find(L'=');
		if (equals == std::wstring::npos)
			continue;
		const std::wstring key = WithoutSpaces(line.substr(0, equals));
		if (!key.empty())
			values[key] = WithoutSpaces(line.substr(equals + 1));
	}
	return values;
}

bool SettingsMenu::IgnoringCase::operator()(const std::wstring& a, const std::wstring& b) const
{
	return _wcsicmp(a.c_str(), b.c_str()) < 0;
}

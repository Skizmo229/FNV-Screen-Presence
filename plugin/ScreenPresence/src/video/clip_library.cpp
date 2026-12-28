// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See clip_library.h.
#include "clip_library.h"

#include "../util/log.h"

#include <algorithm>
#include <cwchar>
#include <fstream>
#include <sstream>
#include <string_view>
#include <utility>

namespace
{
	constexpr std::wstring_view kRestEnding = L"_rest";
	constexpr std::wstring_view kFileEnding = L".mp4";

	using Words = std::vector<std::wstring>;

	// The words of each line of a text file that has any. The names of clips are plain ASCII.
	std::vector<Words> ReadWords(const std::wstring& path)
	{
		std::vector<Words> lines;
		std::ifstream file(path.c_str());
		for (std::string line; std::getline(file, line);)
		{
			std::istringstream stream(line);
			Words words;
			for (std::string word; stream >> word;)
				words.emplace_back(word.begin(), word.end());
			if (!words.empty())
				lines.push_back(std::move(words));
		}
		return lines;
	}

	// {the first word of each line: the number behind it} of a text file.
	std::map<std::wstring, int> ReadNumbers(const std::wstring& path)
	{
		std::map<std::wstring, int> numbers;
		for (const Words& line : ReadWords(path))
			if (line.size() > 1)
				numbers[line[0]] = _wtoi(line[1].c_str());
		return numbers;
	}

	bool EndsWith(const std::wstring& text, std::wstring_view ending)
	{
		return text.size() >= ending.size() && text.compare(text.size() - ending.size(), ending.size(), ending) == 0;
	}

	// The entry of that name, or a value of 0 or an empty text.
	template <class Value>
	Value Find(const std::map<std::wstring, Value>& all, const std::wstring& name)
	{
		const auto found = all.find(name);
		return found == all.end() ? Value() : found->second;
	}

	// "..._0014b667_3" after "..._0014b667_2", for a step of 1. Empty if there is no such number.
	std::wstring CountOn(const std::wstring& name, int step)
	{
		const size_t underscore = name.find_last_of(L'_');
		if (underscore == std::wstring::npos)
			return {};
		const int number = _wtoi(name.c_str() + underscore + 1) + step;
		return number < 1 ? std::wstring() : name.substr(0, underscore + 1) + std::to_wstring(number);
	}
}

void ClipLibrary::Read(const std::wstring& folder)
{
	folder_ = folder;
	eyesShut_.clear();
	for (const Words& line : ReadWords(folder_ + L"\\_late.txt"))
		eyesShut_.push_back(line[0]);
	leadMs_ = ReadNumbers(folder_ + L"\\_lead.txt");
	restsAtMs_ = ReadNumbers(folder_ + L"\\_pause.txt");
	ReadOrder();
	ListFiles();
	FindSpeeches();
	if (still_.pixels.empty() && !LoadBmp(folder_ + L"\\_portrait.bmp", still_.pixels, still_.width, still_.height))
		still_.pixels.clear();
	Log("player: %zu speeches, %zu files, idle loop %s, still portrait %s", speeches_.size(), names_.size(),
	    Has(kIdle) ? "yes" : "no", still_.pixels.empty() ? "no" : "yes");
}

void ClipLibrary::ReadOrder()
{
	voiceSeconds_.clear();
	after_.clear();
	before_.clear();
	for (Words& speech : ReadWords(folder_ + L"\\_order.txt"))
	{
		for (std::wstring& line : speech)
		{
			const size_t colon = line.find(L':');
			if (colon == std::wstring::npos)
				continue;
			const double seconds = _wtof(line.c_str() + colon + 1);
			line.resize(colon);
			voiceSeconds_[line] = seconds;
		}
		for (size_t i = 1; i < speech.size(); ++i)
		{
			after_[speech[i - 1]] = speech[i];
			before_[speech[i]] = speech[i - 1];
		}
	}
}

void ClipLibrary::ListFiles()
{
	names_.clear();
	WIN32_FIND_DATAW entry;
	const HANDLE search = FindFirstFileW(PathOf(L"*").c_str(), &entry);
	if (search == INVALID_HANDLE_VALUE)
		return;
	do
	{
		const std::wstring file(entry.cFileName);
		names_.push_back(file.substr(0, file.size() - kFileEnding.size()));
	} while (FindNextFileW(search, &entry));
	FindClose(search);
	std::sort(names_.begin(), names_.end());
}

void ClipLibrary::FindSpeeches()
{
	speeches_.clear();
	for (const Words& line : ReadWords(folder_ + L"\\_scene.txt"))
		if (Has(line[0]))
			speeches_.push_back(line[0]);
	if (!speeches_.empty())
		return;
	for (const std::wstring& name : names_)
		if (name[0] != L'_' && !EndsWith(name, kRestEnding) && !Has(Neighbour(name, -1)))
			speeches_.push_back(name);
}

bool ClipLibrary::Has(const std::wstring& name) const
{
	return !name.empty() && std::binary_search(names_.begin(), names_.end(), name);
}

void ClipLibrary::Forget(const std::wstring& name)
{
	names_.erase(std::remove(names_.begin(), names_.end(), name), names_.end());
}

std::wstring ClipLibrary::PathOf(const std::wstring& name) const
{
	return (folder_ + L"\\" + name).append(kFileEnding);
}

std::wstring ClipLibrary::OwnRest(const std::wstring& name) const
{
	const std::wstring rest = std::wstring(name).append(kRestEnding);
	return Has(rest) ? rest : std::wstring();
}

std::wstring ClipLibrary::RestAfterSpeech(const std::wstring& name) const
{
	const std::wstring rest = OwnRest(LastOfSpeech(name));
	if (!rest.empty())
		return rest;
	return Has(kIdle) ? kIdle : std::wstring();
}

std::wstring ClipLibrary::LastOfSpeech(const std::wstring& name) const
{
	std::wstring last = name;
	for (std::wstring next = LineAfter(last); !next.empty(); next = LineAfter(last))
	{
		// Without an order, the numbers go on for ever: the speech ends where the clips do.
		if (after_.empty() && !Has(next))
			break;
		last = next;
	}
	return last;
}

double ClipLibrary::VoiceSeconds(const std::wstring& name) const
{
	return Find(voiceSeconds_, name);
}

int ClipLibrary::LeadMs(const std::wstring& name) const
{
	return Find(leadMs_, name);
}

int ClipLibrary::RestsAtMs(const std::wstring& name) const
{
	return Find(restsAtMs_, name);
}

bool ClipLibrary::BeginsWithShutEyes(const std::wstring& name) const
{
	return std::find(eyesShut_.begin(), eyesShut_.end(), name) != eyesShut_.end();
}

std::wstring ClipLibrary::Neighbour(const std::wstring& name, int step) const
{
	if (after_.empty())
		return CountOn(name, step);
	return Find(step > 0 ? after_ : before_, name);
}

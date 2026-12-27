// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See log.h.
#include "log.h"

#include "../engine/corner_message.h"

#include <windows.h>

#include <cstdarg>
#include <cstring>

FILE* g_logFile = nullptr;

namespace
{
	constexpr size_t kLongestLine = 4096;  // the settings are the longest, with about half of that
}

void OpenLog(const std::wstring& path)
{
	g_logFile = _wfopen(path.c_str(), L"w");
}

void Log(const char* format, ...)
{
	if (!g_logFile)
		return;
	SYSTEMTIME time;
	GetLocalTime(&time);
	char line[kLongestLine];
	const int begin = snprintf(line, sizeof(line), "%02d:%02d:%02d.%03d  ", time.wHour, time.wMinute, time.wSecond,
	                           time.wMilliseconds);
	va_list arguments;
	va_start(arguments, format);
	vsnprintf(line + begin, sizeof(line) - begin - 1, format, arguments);
	va_end(arguments);
	strcat_s(line, "\n");
	fputs(line, g_logFile);  // in one go: other threads write their lines, too
	fflush(g_logFile);
}

void Notify(const char* format, ...)
{
	char text[256];
	va_list arguments;
	va_start(arguments, format);
	vsnprintf(text, sizeof(text), format, arguments);
	va_end(arguments);
	Log("notify: %s", text);
	engine::ShowCornerMessage(text);
}

std::string Narrow(const std::wstring& text)
{
	if (text.empty())
		return {};
	const int length = static_cast<int>(text.size());
	const int size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), length, nullptr, 0, nullptr, nullptr);
	std::string narrow(size, '\0');
	WideCharToMultiByte(CP_UTF8, 0, text.c_str(), length, &narrow[0], size, nullptr, nullptr);
	return narrow;
}

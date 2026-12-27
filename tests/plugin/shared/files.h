// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The files that tests read and write. A test runs in a folder of its own and writes only there; the face files and the
// settings lie beside the program (docs/TESTING.md).
#pragma once

#include <string>

// The whole text of a file; empty if it can't be read.
std::string ReadText(const std::wstring& path);
void WriteText(const std::wstring& path, const std::string& text);

// The folder in which the test runs.
std::wstring TestFolder();

// A file beside the program.
std::wstring BesideProgram(const std::wstring& name);

// An empty folder in the test's own: where there are no videos.
std::wstring FolderWithoutVideos();

// The settings as they are delivered, before the runner adds what is only for testing, and the values of the menu that
// belong to them.
std::wstring DeliveredSettings();
std::wstring DeliveredMenuValues();

// A copy of a settings file in the test's own folder. As long as it exists, the plugin uses it: the test can change
// settings without disturbing the others.
class OwnSettings
{
public:
	// original: of what it is a copy. name: of the copy.
	OwnSettings(const std::wstring& original, const std::wstring& name);
	~OwnSettings();
	OwnSettings(const OwnSettings&) = delete;
	OwnSettings& operator=(const OwnSettings&) = delete;

	// What the file says, and what it is to say. The plugin sees it when it reads the file again.
	std::wstring Get(const wchar_t* key) const;
	void Set(const wchar_t* key, const std::wstring& value);

	const std::wstring& Path() const { return path_; }

private:
	std::wstring path_;
};

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// A folder for the files that a part of the plugin is to read. It is empty at first, and gone afterwards.
#pragma once

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <string>

class TemporaryFolder
{
public:
	TemporaryFolder() :
		path_(std::filesystem::temp_directory_path() /
		      ("ScreenPresence_unit_tests_" + std::to_string(GetCurrentProcessId())))
	{
		std::filesystem::create_directories(path_);
	}

	~TemporaryFolder()
	{
		std::error_code ignored;
		std::filesystem::remove_all(path_, ignored);
	}

	TemporaryFolder(const TemporaryFolder&) = delete;
	TemporaryFolder& operator=(const TemporaryFolder&) = delete;

	void Write(const std::string& name, const std::string& text) const { std::ofstream(path_ / name) << text; }

	std::wstring Path() const { return path_.wstring(); }

private:
	std::filesystem::path path_;
};

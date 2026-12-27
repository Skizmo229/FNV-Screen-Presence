// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Where the pictures go: into a file, or into the standard input of a command such as ffmpeg.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

class PictureOutput
{
public:
	// target: the name of a file; or a command behind "|" or ">". Throws a std::runtime_error if it can't be opened.
	explicit PictureOutput(const std::wstring& target);
	PictureOutput(const PictureOutput&) = delete;
	PictureOutput& operator=(const PictureOutput&) = delete;
	~PictureOutput();  // completes the file, or waits for the command

	bool IsCommand() const { return isCommand_; }

	// The "|" says that the robot is to be alive while it says nothing.
	bool WantsLively() const { return wantsLively_; }

	// Writes the first so many bytes of a picture; nothing if there is none yet.
	void Write(const std::vector<uint8_t>& picture, size_t bytes);

private:
	bool isCommand_;
	bool wantsLively_;
	FILE* file_;
};

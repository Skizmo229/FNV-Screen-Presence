// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See picture_output.h.
#include "picture_output.h"

#include <stdexcept>

PictureOutput::PictureOutput(const std::wstring& target) :
	isCommand_(!target.empty() && (target[0] == L'|' || target[0] == L'>')),
	wantsLively_(!target.empty() && target[0] == L'|'),
	file_(isCommand_ ? _wpopen(target.c_str() + 1, L"wb") : _wfopen(target.c_str(), L"wb"))
{
	if (!file_)
		throw std::runtime_error("can't write the pictures");
}

PictureOutput::~PictureOutput()
{
	if (isCommand_)
		_pclose(file_);
	else
		fclose(file_);
}

void PictureOutput::Write(const std::vector<uint8_t>& picture, size_t bytes)
{
	if (picture.size() >= bytes)
		fwrite(picture.data(), 1, bytes, file_);
}

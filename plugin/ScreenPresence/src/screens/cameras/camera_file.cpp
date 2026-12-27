// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See camera_file.h.
#include "camera_file.h"

#include <cstdio>
#include <cstring>

namespace
{
	constexpr char kMagic[] = {'C', 'A', 'M', 'E', 'R', 'A', 'S', '1'};
	constexpr size_t kBytesPerColour = 3;

	uint32_t NumberAt(const uint8_t* bytes)
	{
		uint32_t number;
		memcpy(&number, bytes, sizeof(number));
		return number;
	}
}

bool CameraFile::Read(const std::wstring& path)
{
	if (!ReadBytes(path))
		return false;
	position_ = 0;
	const uint8_t* const magic = Take(sizeof(kMagic));
	const uint8_t* const views = Take(sizeof(uint32_t));
	if (!magic || !views || memcmp(magic, kMagic, sizeof(kMagic)) != 0 || NumberAt(views) != kViews)
		return false;
	for (CameraView& view : views_)
	{
		const uint8_t* const size = Take(sizeof(uint32_t));
		view.size = size ? static_cast<int>(NumberAt(size)) : 0;
		if (view.size != kLargeViewSize && view.size != kSmallViewSize)
			return false;
		view.pixels = Take(static_cast<size_t>(view.size) * view.size * kBytesPerColour);
		if (!view.pixels)
			return false;
	}
	darkGlass_ = Take(kDarkGlassSize * kDarkGlassSize * kBytesPerColour);
	darkGlassGlow_ = Take(kDarkGlassSize * kDarkGlassSize * kBytesPerColour);
	glowOfTones_ = Take(kTones * kBytesPerColour);
	return darkGlass_ && darkGlassGlow_ && glowOfTones_ && position_ == bytes_.size();
}

bool CameraFile::ReadBytes(const std::wstring& path)
{
	FILE* const file = _wfopen(path.c_str(), L"rb");
	if (!file)
		return false;
	fseek(file, 0, SEEK_END);
	const long size = ftell(file);
	fseek(file, 0, SEEK_SET);
	bytes_.resize(size > 0 ? size : 0);
	const bool isRead = fread(bytes_.data(), 1, bytes_.size(), file) == bytes_.size();
	fclose(file);
	return isRead;
}

// The next part of the file, so many bytes long; null if the file ends before that.
const uint8_t* CameraFile::Take(size_t count)
{
	if (count > bytes_.size() - position_)
		return nullptr;
	const uint8_t* const part = bytes_.data() + position_;
	position_ += count;
	return part;
}

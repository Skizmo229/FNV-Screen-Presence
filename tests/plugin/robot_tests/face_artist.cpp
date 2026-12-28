// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See face_artist.h. A drawing comes with its smaller copies, one behind the other.
#include "face_artist.h"

#include "shared/files.h"

#include <algorithm>
#include <stdexcept>

namespace
{
	// The picture of this size that begins at that byte.
	Picture PictureAt(const std::vector<uint8_t>& points, size_t begin, int width, int height)
	{
		Picture picture(width, height);
		std::copy_n(points.begin() + begin, picture.points.size(), picture.points.begin());
		return picture;
	}
}

FaceArtist::FaceArtist(const std::wstring& faceFile, const face::FaceLook& look)
{
	if (!drawing_.Load(BesideProgram(faceFile), look))
		throw std::runtime_error("a face file beside the program can't be used");
}

Picture FaceArtist::Level(const face::Pose& pose, int level)
{
	drawing_.Draw(pose, points_);
	size_t begin = 0;
	int size = face::kPictureSize;
	for (int i = 0; i < level; ++i)
	{
		begin += static_cast<size_t>(size) * size * kPointBytes;
		size /= 2;
	}
	return PictureAt(points_, begin, size, size);
}

Picture FaceArtist::DrawBigScreen(const face::Pose& pose)
{
	drawing_.DrawBigScreen(pose, points_);
	const face::BigScreen& screen = drawing_.Face().bigScreen;
	const size_t begin = static_cast<size_t>(screen.width) * screen.height * kPointBytes;
	return PictureAt(points_, begin, screen.width / 2, screen.height / 2);
}

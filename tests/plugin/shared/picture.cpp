// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See picture.h.
#include "picture.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace
{
	// Four bytes for each point. The game's own textures are compressed.
	bool IsPlain(D3DFORMAT format)
	{
		return format == D3DFMT_X8R8G8B8 || format == D3DFMT_A8R8G8B8;
	}

	RECT WholeOf(const Picture& picture)
	{
		return {0, 0, picture.width, picture.height};
	}

	int CountOf(int length, int every)
	{
		return (length + every - 1) / every;
	}

	// How many points of an area are looked at.
	int PointsIn(const RECT& area, int every)
	{
		return CountOf(area.right - area.left, every) * CountOf(area.bottom - area.top, every);
	}

	// By how much they differ all together if `expected` has moved by so much. Stops as soon as it is more than `most`.
	int SumOfDifferences(const Picture& picture, const Picture& expected, Channel channel, const RECT& area, int right,
	                     int down, int every, int most)
	{
		const int columns = CountOf(area.right - area.left, every);
		const size_t step = every * kPointBytes;
		int sum = 0;
		for (int y = area.top; y < area.bottom && sum <= most; y += every)
		{
			const uint8_t* seen = picture.At(area.left + right, y + down) + channel;
			const uint8_t* wanted = expected.At(area.left, y) + channel;
			for (int i = 0; i < columns; ++i)
				sum += abs(seen[i * step] - wanted[i * step]);
		}
		return sum;
	}
}

Picture::Picture(int itsWidth, int itsHeight) :
	width(itsWidth), height(itsHeight), points(static_cast<size_t>(itsWidth) * itsHeight * kPointBytes)
{
}

bool ReadTexture(IDirect3DTexture9* texture, int level, Picture& picture)
{
	D3DSURFACE_DESC description;
	D3DLOCKED_RECT locked;
	if (!texture || FAILED(texture->GetLevelDesc(level, &description)) || !IsPlain(description.Format) ||
	    FAILED(texture->LockRect(level, &locked, nullptr, D3DLOCK_READONLY)))
		return false;
	picture = Picture(description.Width, description.Height);
	const uint8_t* from = static_cast<const uint8_t*>(locked.pBits);
	for (int y = 0; y < picture.height; ++y)
		memcpy(picture.At(0, y), from + static_cast<size_t>(y) * locked.Pitch, picture.width * kPointBytes);
	texture->UnlockRect(level);
	return true;
}

Picture Cut(const Picture& whole, int left, int top, int width, int height)
{
	Picture part(width, height);
	for (int y = 0; y < height; ++y)
		memcpy(part.At(0, y), whole.At(left, top + y), width * kPointBytes);
	return part;
}

Picture Doubled(const Picture& half)
{
	Picture whole(half.width * 2, half.height * 2);
	for (int y = 0; y < whole.height; ++y)
	{
		for (int x = 0; x < whole.width; ++x)
			memcpy(whole.At(x, y), half.At(x / 2, y / 2), kPointBytes);
	}
	return whole;
}

void Paste(const Picture& picture, Picture& onto, int left, int top, int every)
{
	for (int y = 0; y < picture.height / every; ++y)
	{
		for (int x = 0; x < picture.width / every; ++x)
			memcpy(onto.At(left + x, top + y), picture.At(x * every, y * every), kPointBytes);
	}
}

double MeanBrightness(const Picture& picture, Channel channel, int every)
{
	return MeanBrightness(picture, channel, WholeOf(picture), every);
}

double MeanBrightness(const Picture& picture, Channel channel, const RECT& area, int every)
{
	double sum = 0;
	int count = 0;
	for (int y = area.top; y < area.bottom; y += every)
	{
		for (int x = area.left; x < area.right; x += every)
		{
			sum += picture.At(x, y)[channel];
			++count;
		}
	}
	return count ? sum / count : 0;
}

double Redness(const Picture& picture, int every)
{
	double red = 0;
	double green = 1;  // or nothing could be said of a black picture
	for (int y = 0; y < picture.height; y += every)
	{
		for (int x = 0; x < picture.width; x += every)
		{
			red += picture.At(x, y)[kRed];
			green += picture.At(x, y)[kGreen];
		}
	}
	return red / green;
}

double Difference(const Picture& a, const Picture& b, Channel channel, int every)
{
	return Difference(a, b, channel, WholeOf(a), every);
}

double Difference(const Picture& a, const Picture& b, Channel channel, const RECT& area, int every)
{
	return static_cast<double>(SumOfDifferences(a, b, channel, area, 0, 0, every, INT_MAX)) / PointsIn(area, every);
}

double SmallestDifference(const Picture& picture, const Picture& expected, Channel channel, const RECT& area,
                          const Shift& shift, int every, double atMost)
{
	const int points = PointsIn(area, every);
	int smallest = static_cast<int>(lround(atMost * points));
	for (int down = -shift.up; down <= shift.down; ++down)
	{
		for (int right = -shift.left; right <= shift.right; ++right)
		{
			const int sum = SumOfDifferences(picture, expected, channel, area, right, down, every, smallest);
			smallest = (std::min)(smallest, sum);
		}
	}
	return static_cast<double>(smallest) / points;
}

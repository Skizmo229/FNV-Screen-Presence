// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See film.h.
#include "film.h"

Film::Film(const std::wstring& path, int width, int height, int filmWidth) :
	pictureBytes_(static_cast<size_t>(width) * height * kBytesPerPixel)
{
	const std::wstring input = L"-f rawvideo -pix_fmt bgr0 -s " + std::to_wstring(width) + L"x" +
	                           std::to_wstring(height) + L" -r " + std::to_wstring(kPicturesPerSecond) + L" -i -";
	const std::wstring output = L"-vf scale=" + std::to_wstring(filmWidth) +
	                            L":-2:flags=area -c:v libx264 -preset veryfast -crf 15 -pix_fmt yuv420p";
	ffmpeg_ = _wpopen((L"ffmpeg -v error -y " + input + L" " + output + L" \"" + path + L"\"").c_str(), L"wb");
}

Film::~Film()
{
	if (ffmpeg_)
		_pclose(ffmpeg_);
}

void Film::Add(const PixelBuffer& picture)
{
	if (!ffmpeg_ || picture.size() != pictureBytes_)
		return;
	fwrite(picture.data(), 1, picture.size(), ffmpeg_);
	++pictures_;
}

EventList::EventList(const std::wstring& film)
{
	const std::wstring path = film.substr(0, film.find_last_of(L'.')) + L".csv";
	file_ = _wfopen(path.c_str(), L"w");
	if (file_)
		fprintf(file_, "second,happens,what\n");
}

EventList::~EventList()
{
	if (file_)
		fclose(file_);
}

void EventList::Add(double second, const std::string& happens, const std::string& what)
{
	if (file_)
		fprintf(file_, "%.3f,%s,%s\n", second, happens.c_str(), what.c_str());
}

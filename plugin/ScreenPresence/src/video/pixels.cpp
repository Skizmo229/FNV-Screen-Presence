// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See pixels.h.
#include "pixels.h"

#include <cstdio>
#include <cstring>
#include <memory>

namespace
{
	constexpr WORD kBitmapMark = 0x4D42;  // "BM"
	constexpr LONG kLongestSide = 8192;   // a file that claims more is broken

	struct FileCloser
	{
		void operator()(FILE* file) const { fclose(file); }
	};
	using File = std::unique_ptr<FILE, FileCloser>;

	template <class Header>
	bool Read(FILE* file, Header& header)
	{
		return fread(&header, sizeof(header), 1, file) == 1;
	}

	// The height is negative when the rows are stored from the top down.
	bool IsUsable(const BITMAPFILEHEADER& file, const BITMAPINFOHEADER& picture)
	{
		return file.bfType == kBitmapMark && (picture.biBitCount == 24 || picture.biBitCount == 32) &&
		       picture.biWidth > 0 && picture.biWidth <= kLongestSide && picture.biHeight != 0 &&
		       picture.biHeight >= -kLongestSide && picture.biHeight <= kLongestSide;
	}
}

bool LoadBmp(const std::wstring& path, PixelBuffer& pixels, UINT& width, UINT& height)
{
	const File file(_wfopen(path.c_str(), L"rb"));
	BITMAPFILEHEADER fileHeader;
	BITMAPINFOHEADER header;
	if (!file || !Read(file.get(), fileHeader) || !Read(file.get(), header) || !IsUsable(fileHeader, header))
		return false;
	const bool topDown = header.biHeight < 0;
	width = header.biWidth;
	height = topDown ? -header.biHeight : header.biHeight;
	const size_t bytesInFile = header.biBitCount / 8;
	std::vector<uint8_t> row((width * bytesInFile + 3) & ~size_t{3});  // rows are filled up to a multiple of four bytes
	pixels.resize(size_t{width} * height * kBytesPerPixel);
	fseek(file.get(), fileHeader.bfOffBits, SEEK_SET);
	for (UINT y = 0; y < height; ++y)
	{
		if (fread(row.data(), row.size(), 1, file.get()) != 1)
			return false;
		uint8_t* to = &pixels[size_t{topDown ? y : height - 1 - y} * width * kBytesPerPixel];
		for (UINT x = 0; x < width; ++x, to += kBytesPerPixel)
		{
			memcpy(to, &row[x * bytesInFile], 3);
			to[3] = 255;
		}
	}
	return true;
}

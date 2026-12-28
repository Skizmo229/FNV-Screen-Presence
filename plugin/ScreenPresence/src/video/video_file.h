// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// A video file, read picture by picture with Windows Media Foundation. video_decoder.cpp uses it, on a thread of its
// own: every call here can take as long as it likes. The sound of a file is ignored.
#pragma once

#include "media_time.h"
#include "pixels.h"

#include <mfidl.h>
#include <mfreadwrite.h>
#include <windows.h>
#include <wrl/client.h>

#include <cstdint>
#include <string>

class VideoFile
{
public:
	enum class Step
	{
		kPicture,  // there is a picture: CopyPicture() gets it
		kNothing,  // none yet: go on
		kEnd,      // that was the last one
		kError,
	};

	// Opens the file. windowsConverts: leaves the conversion of the colours to Media Foundation, which is slow; only
	// for comparing the two. False if it can't be opened or decoded; the log says why.
	bool Open(const std::wstring& path, bool windowsConverts);

	// Goes on to the next picture. time: when it is due, as the file has it; the first one need not be at 0.
	Step Advance(MediaTime& time);

	// Writes the picture that Advance() has found, and lets go of it. pixels has to have the right size already.
	bool CopyPicture(PixelBuffer& pixels);

	// Goes back to the beginning.
	bool Rewind();

	// How long the video is. 0 if the file doesn't say.
	MediaTime Length() const;

	// The size of the video, and how long each picture is shown.
	UINT32 Width() const { return width_; }
	UINT32 Height() const { return height_; }
	MediaTime PictureLength() const { return pictureLength_; }

private:
	HRESULT CreateReader(const std::wstring& path);
	HRESULT ChooseFormat(bool windowsConverts);
	void ReadFormat(IMFMediaType* format);
	void FindVisiblePart(IMFMediaType* format);
	UINT32 BrightnessRows(IMFMediaBuffer* buffer, LONG pitch);
	void CopyRows(const uint8_t* firstRow, LONG pitch, uint8_t* pixels) const;

	Microsoft::WRL::ComPtr<IMFSourceReader> reader_;
	Microsoft::WRL::ComPtr<IMFSample> sample_;  // what Advance() has found
	bool nv12_ = false;           // the decoder's own format, which is converted here; else BGRX
	UINT32 frameWidth_ = 0;       // the size of the decoded pictures, which can be larger than the video
	UINT32 frameHeight_ = 0;
	LONG usualPitch_ = 0;         // bytes from one row to the next, if the buffer doesn't say
	UINT32 left_ = 0;             // where in it the video begins
	UINT32 top_ = 0;
	UINT32 width_ = 0;
	UINT32 height_ = 0;
	MediaTime pictureLength_ = 40 * kMillisecond;  // until the file says otherwise
	bool planesLogged_ = false;
};

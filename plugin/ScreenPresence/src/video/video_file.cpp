// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See video_file.h.
#include "video_file.h"

#include "../util/log.h"
#include "nv12.h"

#include <mfapi.h>
#include <mferror.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <utility>

using Microsoft::WRL::ComPtr;

namespace
{
	constexpr DWORD kVideo = static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
	constexpr DWORD kAllStreams = static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS);
	constexpr DWORD kWholeFile = static_cast<DWORD>(MF_SOURCE_READER_MEDIASOURCE);

	// Access to the bytes of a decoded picture, for as long as this object lives.
	class LockedBuffer
	{
	public:
		// usualPitch and rows: for a buffer that doesn't know its own layout.
		LockedBuffer(IMFMediaBuffer* buffer, LONG usualPitch, UINT32 rows) : buffer_(buffer)
		{
			if (SUCCEEDED(buffer->QueryInterface(IID_PPV_ARGS(&layout_))) &&
			    SUCCEEDED(layout_->Lock2D(&firstRow_, &pitch_)))
				return;
			layout_.Reset();
			DWORD capacity = 0;
			DWORD length = 0;
			if (FAILED(buffer->Lock(&bytes_, &capacity, &length)))
				return;
			pitch_ = usualPitch;
			// A negative pitch: the rows lie from the bottom up.
			firstRow_ = pitch_ < 0 ? bytes_ + size_t{rows - 1} * static_cast<size_t>(-pitch_) : bytes_;
		}

		~LockedBuffer()
		{
			if (layout_)
				layout_->Unlock2D();
			else if (bytes_)
				buffer_->Unlock();
		}

		LockedBuffer(const LockedBuffer&) = delete;
		LockedBuffer& operator=(const LockedBuffer&) = delete;

		const uint8_t* FirstRow() const { return firstRow_; }  // null if it couldn't be locked
		LONG Pitch() const { return pitch_; }

	private:
		IMFMediaBuffer* buffer_;
		ComPtr<IMF2DBuffer> layout_;
		BYTE* bytes_ = nullptr;
		BYTE* firstRow_ = nullptr;
		LONG pitch_ = 0;
	};
}

bool VideoFile::Open(const std::wstring& path, bool windowsConverts)
{
	HRESULT result = CreateReader(path);
	if (FAILED(result))
	{
		Log("decoder: can't open %s (hr=0x%08X)", Narrow(path).c_str(), static_cast<unsigned>(result));
		return false;
	}
	result = ChooseFormat(windowsConverts);
	ComPtr<IMFMediaType> format;
	if (SUCCEEDED(result))
		result = reader_->GetCurrentMediaType(kVideo, &format);
	if (FAILED(result))
	{
		Log("decoder: can't get NV12 or RGB32 output (hr=0x%08X)", static_cast<unsigned>(result));
		return false;
	}
	ReadFormat(format.Get());
	Log("decoder: %s  %s frame %ux%u, picture %ux%u at %u,%u, stride %d", Narrow(path).c_str(),
	    nv12_ ? "NV12" : "RGB32", frameWidth_, frameHeight_, width_, height_, left_, top_,
	    static_cast<int>(usualPitch_));
	return true;
}

HRESULT VideoFile::CreateReader(const std::wstring& path)
{
	ComPtr<IMFAttributes> attributes;
	HRESULT result = MFCreateAttributes(&attributes, 1);
	if (SUCCEEDED(result))
		result = attributes->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
	if (SUCCEEDED(result))
		result = MFCreateSourceReaderFromURL(path.c_str(), attributes.Get(), &reader_);
	if (FAILED(result))
		return result;
	reader_->SetStreamSelection(kAllStreams, FALSE);
	reader_->SetStreamSelection(kVideo, TRUE);
	return result;
}

// Asks for the decoder's own format, NV12, which nv12.cpp converts much faster than Media Foundation would. If there is
// a decoder that doesn't give that, for BGRX.
HRESULT VideoFile::ChooseFormat(bool windowsConverts)
{
	ComPtr<IMFMediaType> wanted;
	HRESULT result = MFCreateMediaType(&wanted);
	if (FAILED(result))
		return result;
	wanted->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
	wanted->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
	result = reader_->SetCurrentMediaType(kVideo, nullptr, wanted.Get());
	nv12_ = SUCCEEDED(result) && !windowsConverts;
	if (nv12_)
		return result;
	wanted->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
	return reader_->SetCurrentMediaType(kVideo, nullptr, wanted.Get());
}

void VideoFile::ReadFormat(IMFMediaType* format)
{
	MFGetAttributeSize(format, MF_MT_FRAME_SIZE, &frameWidth_, &frameHeight_);
	const UINT32 fullRow = nv12_ ? frameWidth_ : frameWidth_ * static_cast<UINT32>(kBytesPerPixel);
	usualPitch_ = static_cast<LONG>(MFGetAttributeUINT32(format, MF_MT_DEFAULT_STRIDE, fullRow));
	UINT32 pictures = 0;
	UINT32 seconds = 0;
	if (SUCCEEDED(MFGetAttributeRatio(format, MF_MT_FRAME_RATE, &pictures, &seconds)) && pictures && seconds)
		pictureLength_ = kSecond * seconds / pictures;
	FindVisiblePart(format);
}

// Videos are stored in blocks of 16 pixels; what goes beyond the picture is not to be seen.
void VideoFile::FindVisiblePart(IMFMediaType* format)
{
	width_ = frameWidth_;
	height_ = frameHeight_;
	MFVideoArea visible;
	UINT32 size = 0;
	UINT8* const bytes = reinterpret_cast<UINT8*>(&visible);
	if (FAILED(format->GetBlob(MF_MT_MINIMUM_DISPLAY_APERTURE, bytes, sizeof(visible), &size)))
		return;
	if (visible.Area.cx <= 0 || visible.Area.cy <= 0)
		return;
	left_ = visible.OffsetX.value;
	top_ = visible.OffsetY.value;
	width_ = visible.Area.cx;
	height_ = visible.Area.cy;
}

MediaTime VideoFile::Length() const
{
	PROPVARIANT length = {};
	if (FAILED(reader_->GetPresentationAttribute(kWholeFile, MF_PD_DURATION, &length)))
		return 0;
	return length.vt == VT_UI8 ? static_cast<MediaTime>(length.uhVal.QuadPart) : 0;
}

VideoFile::Step VideoFile::Advance(MediaTime& time)
{
	sample_.Reset();
	DWORD flags = 0;
	const HRESULT result = reader_->ReadSample(kVideo, 0, nullptr, &flags, &time, &sample_);
	if (FAILED(result))
	{
		Log("decoder: ReadSample failed (hr=0x%08X)", static_cast<unsigned>(result));
		return Step::kError;
	}
	if (flags & MF_SOURCE_READERF_ENDOFSTREAM)
	{
		sample_.Reset();
		return Step::kEnd;
	}
	return sample_ ? Step::kPicture : Step::kNothing;
}

bool VideoFile::CopyPicture(PixelBuffer& pixels)
{
	const ComPtr<IMFSample> sample = std::move(sample_);  // the decoder needs it back soon
	ComPtr<IMFMediaBuffer> buffer;
	if (FAILED(sample->ConvertToContiguousBuffer(&buffer)))
		return false;
	const LockedBuffer locked(buffer.Get(), usualPitch_, frameHeight_);
	if (!locked.FirstRow())
		return false;
	if (!nv12_)
	{
		CopyRows(locked.FirstRow(), locked.Pitch(), pixels.data());
		return true;
	}
	Nv12Picture picture;
	picture.firstRow = locked.FirstRow();
	picture.pitch = locked.Pitch();
	picture.brightnessRows = BrightnessRows(buffer.Get(), locked.Pitch());
	picture.left = left_;
	picture.top = top_;
	picture.width = width_;
	picture.height = height_;
	ConvertNv12(picture, pixels.data());
	return true;
}

// How many rows the first plane of an NV12 buffer has, which is where the second one begins. It can be more than the
// frame size says (1088 for a height of 1080), and nothing tells that; but both planes together have one and a half
// times as many rows, so it follows from the length of the buffer.
UINT32 VideoFile::BrightnessRows(IMFMediaBuffer* buffer, LONG pitch)
{
	DWORD length = 0;
	buffer->GetCurrentLength(&length);
	const uint64_t rowLength = static_cast<uint64_t>(pitch < 0 ? -pitch : pitch);
	const UINT32 fromLength = rowLength ? static_cast<UINT32>(uint64_t{length} * 2 / (3 * rowLength)) : 0;
	const UINT32 rows = std::max(fromLength, frameHeight_);
	if (!planesLogged_)
		Log("decoder: NV12 pitch %d, Y plane %u rows, buffer %lu bytes", static_cast<int>(pitch), rows, length);
	planesLogged_ = true;
	return rows;
}

void VideoFile::CopyRows(const uint8_t* firstRow, LONG pitch, uint8_t* pixels) const
{
	const size_t rowLength = width_ * kBytesPerPixel;
	for (UINT32 y = 0; y < height_; ++y)
	{
		const uint8_t* const from = firstRow + static_cast<ptrdiff_t>(top_ + y) * pitch + left_ * kBytesPerPixel;
		memcpy(pixels + y * rowLength, from, rowLength);
	}
}

bool VideoFile::Rewind()
{
	PROPVARIANT beginning = {};
	beginning.vt = VT_I8;
	const HRESULT result = reader_->SetCurrentPosition(GUID_NULL, beginning);
	if (FAILED(result))
		Log("decoder: can't rewind (hr=0x%08X)", static_cast<unsigned>(result));
	return SUCCEEDED(result);
}

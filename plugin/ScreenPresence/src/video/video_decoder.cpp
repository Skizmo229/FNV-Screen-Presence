// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See video_decoder.h. The functions from Run() on belong to the decoder's own thread.
#include "video_decoder.h"

#include "../util/log.h"
#include "video_file.h"

#include <objbase.h>

#include <utility>

namespace
{
	constexpr size_t kFramesAhead = 4;  // 160 ms; each takes 7 MB
}

VideoDecoder::~VideoDecoder()
{
	RequestStop();
	if (thread_.joinable())
		thread_.join();
}

void VideoDecoder::Start(const std::wstring& path, const DecoderOptions& options)
{
	options_ = options;
	busy_.Set(true);
	thread_ = std::thread([this, path] { Run(path); });
}

void VideoDecoder::RequestStop()
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		stopRequested_ = true;
	}
	changed_.notify_all();
}

bool VideoDecoder::HasFrame() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return !frames_.empty();
}

bool VideoDecoder::Finished() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return allDecoded_ && frames_.empty();
}

MediaTime VideoDecoder::EndTime() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return endTime_;
}

int VideoDecoder::PopUpTo(MediaTime time, VideoFrame& frame)
{
	int taken = 0;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		while (!frames_.empty() && frames_.front().time <= time)
		{
			if (!frame.pixels.empty())
				unused_.push_back(std::move(frame.pixels));
			frame = std::move(frames_.front());
			frames_.pop_front();
			++taken;
		}
		if (taken && !allDecoded_)
			busy_.Set(true);
	}
	if (taken)
		changed_.notify_all();
	return taken;
}

bool VideoDecoder::Peek(PixelBuffer& pixels) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (frames_.empty())
		return false;
	pixels = frames_.front().pixels;
	return true;
}

bool VideoDecoder::PeekAt(MediaTime time, VideoFrame& frame) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	const VideoFrame* last = nullptr;
	for (const VideoFrame& each : frames_)
		if (each.time <= time)
			last = &each;
	if (last)
		frame = *last;
	return last != nullptr;
}

void VideoDecoder::Recycle(PixelBuffer&& pixels)
{
	std::lock_guard<std::mutex> lock(mutex_);
	unused_.push_back(std::move(pixels));
}

void VideoDecoder::Run(const std::wstring& path)
{
	const bool comStarted = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
	{
		VideoFile file;  // has to be gone before COM is
		const MediaTime lastTime = file.Open(path, options_.windowsConverts) ? DecodeAll(file) : 0;
		failed_ = decoded_ == 0;
		std::lock_guard<std::mutex> lock(mutex_);
		allDecoded_ = true;
		endTime_ = lastTime + file.PictureLength();
	}
	if (comStarted)
		CoUninitialize();
	busy_.Set(false);
	stopped_ = true;
}

// Decodes one picture after the other, until the video is over or nobody wants it any more. Returns the time of the
// last picture.
MediaTime VideoDecoder::DecodeAll(VideoFile& file)
{
	width_ = file.Width();
	height_ = file.Height();
	length_ = file.Length();
	MediaTime firstTime = 0;   // of the first picture, as the file has it
	MediaTime roundBegan = 0;  // where this round of a loop begins
	MediaTime lastTime = 0;
	while (WaitForRoom())
	{
		MediaTime time = 0;
		const VideoFile::Step step = file.Advance(time);
		if (step == VideoFile::Step::kError)
			break;
		if (step == VideoFile::Step::kNothing)
			continue;
		if (step == VideoFile::Step::kEnd)
		{
			if (!options_.loop || decoded_ == 0 || !file.Rewind())
				break;
			roundBegan = lastTime + file.PictureLength();
			continue;
		}
		if (decoded_ == 0)
			firstTime = time;
		VideoFrame frame{TakeBuffer(), roundBegan + time - firstTime};
		if (!file.CopyPicture(frame.pixels))
			continue;
		lastTime = frame.time;
		Push(std::move(frame));
		++decoded_;
	}
	Log("decoder: done, %d frames", decoded_);
	return lastTime;
}

// Waits until some of the pictures have been taken. False if the thread has to end.
bool VideoDecoder::WaitForRoom()
{
	std::unique_lock<std::mutex> lock(mutex_);
	if (frames_.size() >= kFramesAhead)
		busy_.Set(false);
	changed_.wait(lock, [this] { return stopRequested_ || frames_.size() < kFramesAhead; });
	return !stopRequested_;
}

PixelBuffer VideoDecoder::TakeBuffer()
{
	const size_t size = size_t{width_} * height_ * kBytesPerPixel;
	std::lock_guard<std::mutex> lock(mutex_);
	if (unused_.empty())
		return PixelBuffer(size);
	PixelBuffer buffer = std::move(unused_.back());
	unused_.pop_back();
	buffer.resize(size);
	return buffer;
}

void VideoDecoder::Push(VideoFrame&& frame)
{
	std::lock_guard<std::mutex> lock(mutex_);
	frames_.push_back(std::move(frame));
}

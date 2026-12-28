// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Decodes a video on a thread of its own, a few pictures ahead, so that the game never waits for one. open_clips.h
// holds one for each clip that is open. All functions but the destructor return at once.
#pragma once

#include "../util/busy_mark.h"
#include "media_time.h"
#include "pixels.h"

#include <windows.h>

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class VideoFile;

struct VideoFrame
{
	PixelBuffer pixels;
	MediaTime time = 0;  // when it is due, counted from the first picture
};

struct DecoderOptions
{
	bool loop = false;             // starts over at the end; the times go on as if it were one long video
	bool windowsConverts = false;  // uses Media Foundation's own conversion of the colours, for comparing the two
};

class VideoDecoder
{
public:
	// Stops the thread and waits for it.
	~VideoDecoder();

	// Opens the file and begins. Once for each decoder.
	void Start(const std::wstring& path, const DecoderOptions& options = {});

	// Lets the thread end soon.
	void RequestStop();

	// Whether the thread has nothing left to do, so that destroying this won't wait.
	bool Stopped() const { return stopped_; }

	// Whether a picture is ready.
	bool HasFrame() const;

	// Whether all pictures have been taken, or there never were any.
	bool Finished() const;

	// For the tests: whether it ended without a single picture.
	bool Failed() const { return failed_; }

	// The size of the pictures. Known once HasFrame() has been true.
	UINT32 Width() const { return width_; }
	UINT32 Height() const { return height_; }

	// How long the video is. 0 while it isn't open yet, and if the file doesn't say.
	MediaTime Length() const { return length_; }

	// When the time of the last picture is over. Known once Finished() is true.
	MediaTime EndTime() const;

	// Takes all pictures that are due at that time, and gives the last of them. Returns how many they were.
	int PopUpTo(MediaTime time, VideoFrame& frame);

	// Copies the next picture without taking it. False if there is none yet.
	bool Peek(PixelBuffer& pixels) const;

	// Copies the last picture that is ready and due at that time, without taking any. False if there is none.
	bool PeekAt(MediaTime time, VideoFrame& frame) const;

	// Gives back a buffer that isn't needed any more, so that the next picture finds one.
	void Recycle(PixelBuffer&& pixels);

private:
	void Run(const std::wstring& path);
	MediaTime DecodeAll(VideoFile& file);
	bool WaitForRoom();
	PixelBuffer TakeBuffer();
	void Push(VideoFrame&& frame);

	std::thread thread_;
	BusyMark busy_;
	DecoderOptions options_;
	std::atomic<bool> stopped_{false};
	std::atomic<bool> failed_{false};
	std::atomic<MediaTime> length_{0};
	UINT32 width_ = 0;
	UINT32 height_ = 0;
	int decoded_ = 0;  // pictures so far; only for the thread itself

	// Shared by both threads, under the mutex.
	mutable std::mutex mutex_;
	std::condition_variable changed_;
	std::deque<VideoFrame> frames_;    // decoded, not taken yet
	std::vector<PixelBuffer> unused_;  // buffers of pictures that have been shown
	bool stopRequested_ = false;
	bool allDecoded_ = false;
	MediaTime endTime_ = 0;
};

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Draws the pictures of the security cameras on a thread of its own, one screen after the other, always a few ahead.
// The game's thread takes them (security_cameras.h). The thread reads the file of the cameras itself, and knows nothing
// of the game.
#pragma once

#include "../../util/busy_mark.h"
#include "camera_painter.h"
#include "camera_wall.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

class CameraWorker
{
public:
	CameraWorker() = default;
	~CameraWorker() { Stop(); }

	// Starts the thread. file: ScreenPresence_Cameras.dat. Only while it isn't running.
	void Start(const std::wstring& file, const CameraSettings& settings);

	// Ends it and waits for that, up to one picture long. What it has drawn is dropped.
	void Stop();

	bool IsRunning() const { return thread_.joinable(); }

	// Whether it can't draw anything, because the file isn't as expected. Until the next Start().
	bool HasFailed() const { return hasFailed_; }

	// They count from the next picture on.
	void SetSettings(const CameraSettings& settings);

	// The next picture; nothing if none is ready. The dark screen comes once, first of all; then the others in turn.
	std::optional<PaintedScreen> Take();

	// How long a picture took to draw, on average since Start().
	double AverageDrawMs() const;

private:
	void Run(const std::wstring& file);
	void DrawUntilStopped(const std::wstring& file);
	bool WaitUntilWanted(double due, CameraSettings& settings);
	void Deliver(PaintedScreen picture, double drawSeconds);

	std::thread thread_;
	std::atomic<bool> hasFailed_{false};
	BusyMark busy_;

	// The others belong to the mutex.
	mutable std::mutex mutex_;
	std::condition_variable wake_;
	bool stop_ = false;
	bool hasEnded_ = false;  // the thread
	CameraSettings settings_;
	std::deque<PaintedScreen> ready_;
	double drawSeconds_ = 0;  // for all pictures together
	int drawn_ = 0;
};

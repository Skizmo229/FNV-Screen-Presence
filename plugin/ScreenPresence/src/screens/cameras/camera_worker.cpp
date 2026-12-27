// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See camera_worker.h.
#include "camera_worker.h"

#include "../../util/clock.h"

#include <chrono>
#include <exception>
#include <utility>

namespace
{
	constexpr double kPicturesPerSecond = 8;  // of each screen: such cameras aren't fast
	constexpr size_t kMostReady = 3;
	constexpr int kRoundsAtOnce = 2;  // the first pictures of every screen are drawn without waiting for their time
	constexpr std::chrono::milliseconds kBetweenLooks(4);
}

void CameraWorker::Start(const std::wstring& file, const CameraSettings& settings)
{
	stop_ = false;
	hasEnded_ = false;
	hasFailed_ = false;
	settings_ = settings;
	drawSeconds_ = 0;
	drawn_ = 0;
	busy_.Set(true);
	thread_ = std::thread([this, file] { Run(file); });
}

void CameraWorker::Stop()
{
	if (!thread_.joinable())
		return;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		stop_ = true;
	}
	wake_.notify_all();
	thread_.join();
	busy_.Set(false);
	ready_.clear();
}

void CameraWorker::SetSettings(const CameraSettings& settings)
{
	std::lock_guard<std::mutex> lock(mutex_);
	settings_ = settings;
}

std::optional<PaintedScreen> CameraWorker::Take()
{
	std::optional<PaintedScreen> picture;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		busy_.Set(!hasEnded_);  // time has passed: the thread has to look whether another picture is due
		if (!ready_.empty())
		{
			picture = std::move(ready_.front());
			ready_.pop_front();
		}
	}
	wake_.notify_all();
	return picture;
}

double CameraWorker::AverageDrawMs() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return drawn_ ? drawSeconds_ * 1000 / drawn_ : 0;
}

void CameraWorker::Run(const std::wstring& file)
{
	try
	{
		DrawUntilStopped(file);
	}
	catch (const std::exception&)  // there is no memory left
	{
		hasFailed_ = true;
	}
	std::lock_guard<std::mutex> lock(mutex_);
	hasEnded_ = true;
	busy_.Set(false);
}

void CameraWorker::DrawUntilStopped(const std::wstring& path)
{
	CameraFile file;
	if (!file.Read(path))
	{
		hasFailed_ = true;
		return;
	}
	const CameraPainter painter(file);
	const double start = NowSeconds();
	CameraSettings settings;
	if (!WaitUntilWanted(start, settings))
		return;
	CameraWall wall(settings);
	Deliver(painter.DrawDarkGlass(), NowSeconds() - start);
	for (int count = 0;; ++count)
	{
		const double due = count < kRoundsAtOnce * kCameraScreens
			? start
			: start + count / (kPicturesPerSecond * kCameraScreens);
		if (!WaitUntilWanted(due, settings))
			return;
		const double begun = NowSeconds();
		wall.Update(begun - start, settings);
		const int screen = count % kCameraScreens;
		PaintedScreen picture = painter.Draw(screen, wall.ShotOf(screen, begun - start));
		Deliver(std::move(picture), NowSeconds() - begun);
	}
}

// Sleeps until that time has come and there is room for another picture. False if the thread has to end.
bool CameraWorker::WaitUntilWanted(double due, CameraSettings& settings)
{
	std::unique_lock<std::mutex> lock(mutex_);
	while (!stop_ && (ready_.size() >= kMostReady || NowSeconds() < due))
	{
		busy_.Set(false);
		wake_.wait_for(lock, kBetweenLooks);
	}
	settings = settings_;
	return !stop_;
}

void CameraWorker::Deliver(PaintedScreen picture, double drawSeconds)
{
	std::lock_guard<std::mutex> lock(mutex_);
	ready_.push_back(std::move(picture));
	drawSeconds_ += drawSeconds;
	++drawn_;
}

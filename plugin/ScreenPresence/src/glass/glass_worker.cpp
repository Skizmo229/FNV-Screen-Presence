// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See glass_worker.h.
#include "glass_worker.h"

#include "../faces/drawing/smaller_copies.h"
#include "behind_glass.h"

namespace crt_glass
{
	GlassWorker::~GlassWorker()
	{
		{
			std::lock_guard<std::mutex> lock(mutex_);
			stop_ = true;
		}
		wake_.notify_all();
		if (thread_.joinable())
			thread_.join();
	}

	void GlassWorker::SetPicture(const std::vector<uint8_t>& picture, int width, int height, Kind kind,
	                             int levels)
	{
		if (!thread_.joinable())
			thread_ = std::thread([this] { Run(); });
		{
			std::lock_guard<std::mutex> lock(mutex_);
			picture_ = picture;
			job_.width = width;
			job_.height = height;
			job_.kind = kind;
			job_.levels = levels;
			hasPicture_ = true;
			pictureIsNew_ = true;
			busy_.Set(true);
		}
		wake_.notify_all();
	}

	void GlassWorker::SetView(const View& view)
	{
		{
			std::lock_guard<std::mutex> lock(mutex_);
			if (!hasPicture_ || (view.IsNear(job_.view) && view.roll == job_.view.roll))
				return;
			job_.view = view;
			viewIsNew_ = true;
			busy_.Set(true);
		}
		wake_.notify_all();
	}

	bool GlassWorker::Take(std::vector<uint8_t>& result)
	{
		std::lock_guard<std::mutex> lock(mutex_);
		if (!resultIsNew_)
			return false;
		result.swap(result_);
		resultIsNew_ = false;
		return true;
	}

	void GlassWorker::Discard()
	{
		std::lock_guard<std::mutex> lock(mutex_);
		hasPicture_ = false;
		pictureIsNew_ = false;
		viewIsNew_ = false;
		resultIsNew_ = false;
		job_.view = {};
		++job_.round;
	}

	void GlassWorker::Run()
	{
		std::vector<uint8_t> picture;
		std::vector<uint8_t> result;
		Job job;
		while (WaitForJob(job, picture))
		{
			const size_t bytes = static_cast<size_t>(job.width) * job.height * 4;
			if (picture.size() < bytes)
				continue;
			result.resize(face::BytesOfLevels(job.width, job.height, job.levels));
			PutBehindGlass(picture, result.data(), job.width, job.height, job.kind, job.view);
			face::MakeSmallerCopies(result.data(), job.width, job.height, job.levels);
			std::lock_guard<std::mutex> lock(mutex_);
			if (job.round != job_.round)
				continue;
			result_.swap(result);
			resultIsNew_ = true;
		}
	}

	// Sleeps until there's something to draw; false when the thread has to end. If only the view is new, picture stays
	// the last one.
	bool GlassWorker::WaitForJob(Job& job, std::vector<uint8_t>& picture)
	{
		std::unique_lock<std::mutex> lock(mutex_);
		while (!stop_ && !pictureIsNew_ && !viewIsNew_)
		{
			busy_.Set(false);
			wake_.wait(lock);
		}
		if (stop_)
			return false;
		if (pictureIsNew_)
			picture.swap(picture_);
		pictureIsNew_ = false;
		viewIsNew_ = false;
		job = job_;
		return true;
	}
}

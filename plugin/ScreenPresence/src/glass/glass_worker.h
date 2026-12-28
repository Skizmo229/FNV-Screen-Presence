// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Lays the glass over the pictures of a video on a thread of its own, so that the game doesn't wait for it: the game's
// thread hands a picture over, and takes the result in one of the next frames.
#pragma once

#include "../util/busy_mark.h"
#include "glass_shape.h"
#include "picture_view.h"

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>

namespace crt_glass
{
	class GlassWorker
	{
	public:
		GlassWorker() = default;
		~GlassWorker();  // waits for the thread, up to one picture long

		// The next picture (BGRX, width x height points), which is copied. One that nobody has begun with is left out.
		// levels: how many the result has: the picture, and behind it copies of half the size each.
		void SetPicture(const std::vector<uint8_t>& picture, int width, int height, Kind kind, int levels = 1);

		// The player has moved, or the picture rolls: it's drawn again if that makes a difference.
		void SetView(const View& view);

		// Gives the newest picture that is ready into result; false if there's none that hasn't been taken yet.
		bool Take(std::vector<uint8_t>& result);

		// Forgets the picture and the view. What is still being drawn doesn't come out any more.
		void Discard();

	private:
		struct Job
		{
			int width = 0;
			int height = 0;
			Kind kind = kRobotScreen;
			int levels = 1;
			View view;
			int round = 0;  // counts the calls of Discard()
		};

		void Run();
		bool WaitForJob(Job& job, std::vector<uint8_t>& picture);

		std::thread thread_;
		BusyMark busy_;
		std::mutex mutex_;
		std::condition_variable wake_;
		// all of these belong to mutex_
		Job job_;                       // what is wanted now
		std::vector<uint8_t> picture_;  // the next picture, until the thread takes it
		std::vector<uint8_t> result_;
		bool hasPicture_ = false;       // since the last Discard()
		bool pictureIsNew_ = false;
		bool viewIsNew_ = false;
		bool resultIsNew_ = false;
		bool stop_ = false;
	};
}

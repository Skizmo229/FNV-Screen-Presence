// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Draws a face on a thread of its own, so that the game never waits for it: it is asked for a pose, and the finished
// picture is taken from it some frames later. A drawing takes some milliseconds, which is too much for one frame, but
// there is only one for every fifth frame or so.
#pragma once

#include "../glass/picture_view.h"
#include "../util/busy_mark.h"
#include "drawing/face_drawing.h"
#include "pose.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace face
{
// All functions are for the game's thread.
class FacePainter
{
public:
	// On which kind of screen the face is.
	enum class Target
	{
		kRobot,
		kBigScreen
	};

	// Starts the thread, which begins with loading the file. brightness: 1 is as light as the game's own picture.
	FacePainter(const std::wstring& faceFile, double brightness, Target target = Target::kRobot);

	// Waits for the thread, up to a whole drawing: see Retire.
	~FacePainter();

	// Exactly one of these is true. It fails if the file can't be used, or if the memory is full, also later on.
	bool IsLoading() const { return state_ == State::kLoading; }
	bool IsReady() const { return state_ == State::kReady; }
	bool HasFailed() const { return state_ == State::kFailed; }

	// What is in the file. Only once it is ready.
	const FaceFile& Face() const { return drawing_->Face(); }

	// Asks for this pose. One that was asked for before and isn't begun yet is left out.
	void Ask(const Pose& pose);

	// The player looks at the screen from somewhere else: the last picture is wanted again, as it is seen from there.
	void Turn(const crt_glass::View& view);

	// The newest finished picture, with its smaller copies, unless it was taken before.
	bool Take(std::vector<uint8_t>& picture);

	// Whatever was asked for isn't wanted any more: the face goes to another robot.
	void Drop();

	// How long a drawing takes, on average.
	double MsPerDrawing();

private:
	enum class State
	{
		kLoading,
		kReady,
		kFailed
	};

	// What there is to do.
	struct Order
	{
		Pose pose;
		crt_glass::View view;
		bool isPoseNew = false;
		bool isViewNew = false;
		int owner = 0;  // counts the robots that this face has gone to
	};

	void Run(const std::wstring& faceFile, double brightness);
	bool WaitForOrder(Order& order);
	void Draw(const Order& order);

	const Target target_;
	std::unique_ptr<FaceDrawing> drawing_;
	std::atomic<State> state_{State::kLoading};
	BusyMark busy_;

	// ---- only the thread uses these
	std::vector<uint8_t> behindGlass_;
	std::vector<uint8_t> seen_;
	int ownerOfPicture_ = -1;  // whose picture is behindGlass_

	// ---- shared, under the mutex
	std::mutex mutex_;
	std::condition_variable wake_;
	Order next_;
	bool stops_ = false;
	std::vector<uint8_t> finished_;
	bool isFinishedNew_ = false;
	double drawingMs_ = 0;  // all together
	int drawings_ = 0;

	std::thread thread_;
};

// Gives up a painter without waiting for it. It may be in the middle of a drawing, and giving back its memory takes a
// while too.
void Retire(std::unique_ptr<FacePainter>& painter);
}

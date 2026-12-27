// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See face_painter.h.
#include "face_painter.h"

#include "../util/clock.h"

#include <exception>
#include <utility>

namespace face
{
FacePainter::FacePainter(const std::wstring& faceFile, double brightness, Target target) :
	target_(target), drawing_(new FaceDrawing)
{
	busy_.Set(true);
	thread_ = std::thread([this, faceFile, brightness] { Run(faceFile, brightness); });
}

FacePainter::~FacePainter()
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		stops_ = true;
	}
	wake_.notify_all();
	thread_.join();
}

void FacePainter::Ask(const Pose& pose)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		next_.pose = pose;
		next_.isPoseNew = true;
		busy_.Set(true);
	}
	wake_.notify_all();
}

void FacePainter::Turn(const crt_glass::View& view)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		next_.view = view;
		next_.isViewNew = true;
		busy_.Set(true);
	}
	wake_.notify_all();
}

bool FacePainter::Take(std::vector<uint8_t>& picture)
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (!isFinishedNew_)
		return false;
	picture.swap(finished_);
	isFinishedNew_ = false;
	return true;
}

void FacePainter::Drop()
{
	std::lock_guard<std::mutex> lock(mutex_);
	next_.isPoseNew = false;
	next_.isViewNew = false;
	next_.view = {};
	++next_.owner;
	isFinishedNew_ = false;
}

double FacePainter::MsPerDrawing()
{
	std::lock_guard<std::mutex> lock(mutex_);
	return drawings_ ? drawingMs_ / drawings_ : 0;
}

void FacePainter::Run(const std::wstring& faceFile, double brightness)
{
	try
	{
		const bool isLoaded = drawing_->Load(faceFile, brightness);
		const bool isUsable = isLoaded && (target_ == Target::kRobot || drawing_->Face().hasBigScreen);
		state_ = isUsable ? State::kReady : State::kFailed;
		Order order;
		while (IsReady() && WaitForOrder(order))
			Draw(order);
	}
	catch (const std::exception&)  // out of memory: the game's own picture stays
	{
		state_ = State::kFailed;
	}
	busy_.Set(false);
}

// False when the thread should end.
bool FacePainter::WaitForOrder(Order& order)
{
	std::unique_lock<std::mutex> lock(mutex_);
	while (!stops_ && !next_.isPoseNew && !next_.isViewNew)
	{
		busy_.Set(false);
		wake_.wait(lock);
	}
	if (stops_)
		return false;
	if (next_.isPoseNew)
		std::swap(order.pose, next_.pose);
	order.view = next_.view;
	order.isPoseNew = next_.isPoseNew;
	order.isViewNew = next_.isViewNew;
	order.owner = next_.owner;
	next_.isPoseNew = false;
	next_.isViewNew = false;
	return true;
}

void FacePainter::Draw(const Order& order)
{
	if (order.isPoseNew)
		ownerOfPicture_ = order.owner;
	else if (behindGlass_.empty() || ownerOfPicture_ != order.owner)
		return;  // there is no picture of this robot yet
	const double began = NowSeconds();
	if (target_ == Target::kBigScreen)
	{
		if (order.isPoseNew)
			drawing_->DrawBigScreenBehindGlass(order.pose, behindGlass_);
		drawing_->PutBigGlassInFront(behindGlass_, order.view, seen_);
	}
	else
	{
		if (order.isPoseNew)
			drawing_->DrawBehindGlass(order.pose, behindGlass_);
		FaceDrawing::PutGlassInFront(behindGlass_, order.view, seen_);
	}
	const double took = NowSeconds() - began;
	std::lock_guard<std::mutex> lock(mutex_);
	if (order.owner == next_.owner)
	{
		finished_.swap(seen_);
		isFinishedNew_ = true;
	}
	drawingMs_ += took * 1000;
	++drawings_;
}

void Retire(std::unique_ptr<FacePainter>& painter)
{
	if (painter)
		std::thread([retired = painter.release()] { delete retired; }).detach();
}
}

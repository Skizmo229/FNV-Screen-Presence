// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Turns one picture of a face into another by moving it. A fade between two positions of a head would show two faces;
// here both pictures are bent so that they meet part way (face_movement.h finds out what goes where), and then mixed.
// All the work is done on threads of its own: the caller only hands pictures over, and takes what is ready.
//
// clip_change.h uses it in the game, and tools/morph_loop closes loops of video with it.
#pragma once

#include "../util/busy_mark.h"
#include "face_movement.h"
#include "pixels.h"

#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

class FaceMorph
{
public:
	~FaceMorph();

	// Begins with two pictures of the same size, and works out the movement from one to the other. Ends what was going
	// on.
	void Begin(const PixelBuffer& from, const PixelBuffer& to, int width, int height);

	// Ends the thread and waits for it: at most as long as a picture takes, or the movement.
	void Close();

	// Whether it is at work.
	bool Busy() const;

	// Whether the movement is known, and how far it goes: the part that moves most, and the tenth of the picture that
	// moves most, on average.
	bool MovementKnown() const;
	float FarthestPixels() const;
	float MeanPixels() const;

	// Orders the picture at this part of the way, 0 to 1. to: the newest picture of what comes, which may have gone on
	// since Begin(). share: how much of that one is seen, 0 to 1; as much as he has moved if it isn't given. Only while
	// it isn't Busy().
	void Ask(const PixelBuffer& to, float way, float share);
	void Ask(const PixelBuffer& to, float way) { Ask(to, way, way); }

	// Takes the picture that was ordered. False if it isn't ready.
	bool Take(PixelBuffer& picture);

private:
	void Run();
	void Draw(float way, float share);
	void DrawRows(float way, float share, int firstRow, int endRow);
	void MovementAlongRow(int y, std::vector<float>& right, std::vector<float>& down) const;

	PixelBuffer from_;
	PixelBuffer to_;
	PixelBuffer picture_;
	int width_ = 0;
	int height_ = 0;
	FaceMovement movement_;
	std::thread thread_;
	BusyMark busyMark_;

	// Shared by both threads, under the mutex. While busy_, all the pictures and the movement belong to the thread.
	mutable std::mutex mutex_;
	std::condition_variable changed_;
	bool busy_ = false;
	bool movementKnown_ = false;
	bool pictureReady_ = false;
	bool pictureOrdered_ = false;
	bool stopRequested_ = false;
	float way_ = 0;
	float share_ = 0;
};

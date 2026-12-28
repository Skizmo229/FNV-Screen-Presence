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
	// on. later: a picture that comes a little after the second one, to see how he goes on from there; may be empty.
	void Begin(const PixelBuffer& from, const PixelBuffer& to, int width, int height, PixelBuffer later = {});

	// Ends the thread and waits for it: at most as long as a picture takes, or the movement.
	void Close();

	// Whether it is at work.
	bool Busy() const;

	// Whether the movement is known, and how far it goes: the part that moves most, and the tenth of the picture that
	// moves most, on average.
	bool MovementKnown() const;
	float FarthestPixels() const;
	float MeanPixels() const;

	// The same average for how far his head goes from the second picture to the later one; 0 without that.
	float MeanPixelsAfter() const;

	// Orders the picture at this part of the way, 0 to 1. to: the newest picture of what comes, which may have gone on
	// since Begin(). seen: how much of that one is seen; as much as he has moved if it isn't given. Only while it isn't
	// Busy().
	struct Seen
	{
		float face = 0;  // 0 to 1
		float eyes = 0;  // the same for his eyes, which can shut later than the rest changes
	};
	// ahead: his head is moved on by this part of the way to the later picture as well.
	void Ask(const PixelBuffer& to, float way, const Seen& seen, float ahead = 0);
	void Ask(const PixelBuffer& to, float way) { Ask(to, way, {way, way}); }

	// Takes the picture that was ordered. False if it isn't ready.
	bool Take(PixelBuffer& picture);

private:
	void Run();
	// What was ordered.
	struct Order
	{
		float way = 0;
		Seen seen;
		float ahead = 0;
	};

	// How far a place in the new picture is from the same place in one of the two, in 256ths of a pixel.
	struct Offset
	{
		float right = 0;
		float down = 0;
	};

	void Draw(const Order& order);
	void DrawRows(const Order& order, int firstRow, int endRow);
	void OffsetsAlongRow(int y, const Order& order, std::vector<Offset>& toFrom, std::vector<Offset>& toComing) const;

	PixelBuffer from_;
	PixelBuffer to_;
	PixelBuffer later_;
	PixelBuffer picture_;
	int width_ = 0;
	int height_ = 0;
	std::vector<int> eyesAcross_;  // how much each column belongs to his eyes, in 256ths,
	std::vector<int> eyesDown_;    // and each row
	FaceMovement movement_;
	FaceMovement after_;  // of his head, to the later picture; empty without that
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
	Order order_;
};

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// A set of finished drawings of one face, which all robots of a kind share: drawing every one of them live would be too
// much. The drawings are made once, on a thread of their own, half as large as a live one. Which drawings there are is
// in group_drawings.h.
//
// Smoke that moves is laid over them for each robot (group_smoke.h). For the robots too far away for that, the
// drawings get smoke that stands still.
#pragma once

#include "../faces/geometry.h"
#include "../faces/pose.h"
#include "../screens/screen_texture.h"
#include "../util/busy_mark.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>

class SmokeLoop;

// What a drawing is for.
enum class DrawingUse
{
	kLasting,  // a robot may show it for some time: its smoke is laid over it afterwards
	kPassing,  // it is seen for one step only: its smoke is a part of it
	kBlurred   // the same, and nothing fine can be made out in it: half as large as the others
};

struct PlannedDrawing
{
	face::Pose pose;
	DrawingUse use = DrawingUse::kLasting;
};

// All functions are for the game's thread.
class FinishedDrawings
{
public:
	~FinishedDrawings() { Free(); }

	// Begins to draw them. brightness: 1 is as light as the game's own picture.
	void Start(const std::wstring& faceFile, double brightness, std::vector<PlannedDrawing> plan);

	// Whether they have been started, and not given back since.
	bool IsStarted() const { return isStarted_; }

	// Once per frame: makes the texture of one more drawing when all are drawn. One at a time, so that no frame has to
	// wait long.
	void MakeNextTexture();

	// Whether they can be shown. Never, if the face can't be used or the memory is full.
	bool AreReady() const { return isDrawn_ && !drawings_.empty() && textureCount_ == drawings_.size(); }

	// Drawing number i, in the order of the plan. Once they are ready.
	IDirect3DTexture9* Texture(int i) const { return drawings_[i].texture->Texture(); }

	// The points of a drawing that is to get smoke, half as large as a live one, with the smaller copies behind it;
	// null if it is to get none. They stay where they are in memory until Free. Once they are ready.
	const std::vector<uint8_t>* WithoutSmoke(int i) const;

	// Where the end of the cigar is in drawing i, in points of a live drawing.
	face::Point SmokeFrom(int i) const { return drawings_[i].smokeFrom; }

	// Once per frame: lays smoke that stands still over one more drawing, once they and the smoke are ready.
	void LayStillSmoke(SmokeLoop& smoke, bool red);

	// Gives the memory back. Waits for the thread: until the face file is loaded, or up to one drawing.
	void Free();

private:
	struct Drawing
	{
		std::vector<uint8_t> points;  // with the smaller copies; given back when the texture has them
		face::Point smokeFrom{};
		bool getsSmoke = false;       // its points are kept for that
		bool isSmall = false;
		std::unique_ptr<ScreenTexture> texture;
	};

	void Draw(const std::wstring& faceFile, double brightness, bool hasSmoke, std::vector<PlannedDrawing>& plan);

	std::thread thread_;
	BusyMark busy_;
	std::atomic<bool> stops_{false};
	std::atomic<bool> isDrawn_{false};
	bool isStarted_ = false;
	std::vector<Drawing> drawings_;  // the thread's until all are drawn
	size_t textureCount_ = 0;        // so many have their textures
	size_t smokeCount_ = 0;          // and so many have been looked at for their still smoke
};

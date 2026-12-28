// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The smoke of one cigar, or the steam of one mug, drawn beforehand as a loop. The robots that aren't drawn live share
// finished drawings (finished_drawings.h), which can't have moving smoke in them; so it is laid over those. Every robot
// is at another place in the loop (group_smoke.h).
#pragma once

#include "../faces/drawing/smoke_drawing.h"
#include "../faces/face_look.h"
#include "../faces/geometry.h"
#include "../faces/pose.h"
#include "../util/busy_mark.h"

#include <windows.h>
#include <d3d9.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace crt_glass
{
	class Lens;
}

// Which smoke is laid over a drawing, and where.
struct PlacedSmoke
{
	int step = 0;      // of the loop: 0 to face::kSmokeLoopSteps - 1
	int right = 0;     // how far the cigar in the drawing is from where it is in the loop, in points at half the size
	int down = 0;
	bool red = false;  // in the colours of an alert

	bool IsSamePlace(const PlacedSmoke& other) const
	{
		return step == other.step && right == other.right && down == other.down;
	}
};

// Drawn on a thread of its own; all functions are for the game's thread.
class SmokeLoop
{
public:
	// The drawings over which it is laid are half as large as a live one, and so many points on each side.
	static constexpr int kSize = face::kPictureSize / 2;

	~SmokeLoop() { Free(); }

	// Begins to draw it for a face. usual: how that robot looks most of the time.
	void Start(const std::wstring& faceFile, const face::FaceLook& look, const face::Pose& usual);

	// Whether it can be used. Never, if this face has no smoke.
	bool IsReady() const { return isReady_; }

	// Which smoke belongs to a drawing. smokeFrom: where the end of the cigar is in it, in points of a live drawing;
	// step: any number from 0 on.
	PlacedSmoke Place(face::Point smokeFrom, int step, bool red) const;

	// The part of a drawing in which that smoke is.
	RECT AreaOf(const PlacedSmoke& smoke) const;

	// Writes a part of a texture and of its smaller copies: the drawing (BGRX, kSize points on each side) with the
	// smoke over it. area: at least AreaOf(smoke), and from the same grid of points.
	void LayOver(const std::vector<uint8_t>& drawing, const PlacedSmoke& smoke, const RECT& area,
	             IDirect3DTexture9* texture);

	// Stops drawing, and gives the memory back. Waits for the thread: until the face file is loaded, or up to one
	// drawing of smoke.
	void Free();

private:
	void Draw(const std::wstring& faceFile, const face::FaceLook& look, const face::Pose& usual);
	void Blend(const PlacedSmoke& smoke, const RECT& area);
	void WriteWithCopies(IDirect3DTexture9* texture, const RECT& area);

	std::thread thread_;
	BusyMark busy_;
	std::atomic<bool> stops_{false};
	std::atomic<bool> isReady_{false};

	// ---- what the thread draws; not to be read before it is ready
	std::vector<face::SmokePuff> puffs_;            // one for each step
	uint32_t colours_[2][256] = {};                 // of each brightness, usually and in an alert: 0xFFRRGGBB
	std::shared_ptr<const crt_glass::Lens> glass_;  // in front of it all; null if there is none
	face::Point smokeFrom_{};                       // where the end of the cigar is in it

	// ---- the part of a texture that is just being made
	std::vector<uint8_t> points_;
	std::vector<uint8_t> half_;
};

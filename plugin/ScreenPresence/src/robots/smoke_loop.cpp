// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See smoke_loop.h.
#include "smoke_loop.h"

#include "../faces/drawing/face_drawing.h"
#include "../faces/drawing/smaller_copies.h"
#include "../glass/behind_glass.h"
#include "../screens/vegas_shaders.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <exception>

namespace
{
	using face::kBytesPerPoint;

	// So many of the smaller copies get smoke too; in the others it is less than a point.
	constexpr int kSmallestCopy = 5;
	// A part of the picture begins and ends on whole points of the smallest of those.
	constexpr int kGrid = 1 << kSmallestCopy;

	constexpr uint32_t kRedAndBlue = 0xFF00FF;
	constexpr uint32_t kGreen = 0x00FF00;

	int DownToGrid(int position)
	{
		return position & ~(kGrid - 1);
	}

	LONG InPicture(int position)
	{
		return std::clamp(position, 0, SmokeLoop::kSize);
	}

	// A colour with only so much of its light; 255 is nearly all of it.
	uint32_t Dimmed(uint32_t colour, uint32_t light)
	{
		return (((colour & kRedAndBlue) * light >> 8) & kRedAndBlue) | (((colour & kGreen) * light >> 8) & kGreen);
	}

	// One colour over another. cover: 0 to 256.
	uint32_t Over(uint32_t under, uint32_t colour, uint32_t cover)
	{
		const uint32_t redAndBlue =
			((under & kRedAndBlue) * (256 - cover) + (colour & kRedAndBlue) * cover + 0x800080) >> 8;
		const uint32_t green = ((under & kGreen) * (256 - cover) + (colour & kGreen) * cover + 0x8000) >> 8;
		return 0xFF000000 | (redAndBlue & kRedAndBlue) | (green & kGreen);
	}
}

void SmokeLoop::Start(const std::wstring& faceFile, const face::FaceLook& look, const face::Pose& usual)
{
	busy_.Set(true);
	thread_ = std::thread([this, faceFile, look, usual] {
		try
		{
			Draw(faceFile, look, usual);
		}
		catch (const std::exception&)  // out of memory: no smoke
		{
		}
		busy_.Set(false);
	});
}

// On the thread.
void SmokeLoop::Draw(const std::wstring& faceFile, const face::FaceLook& look, const face::Pose& usual)
{
	const auto drawing = std::make_unique<face::FaceDrawing>();
	if (!drawing->Load(faceFile, look) || !drawing->Face().Smokes())
		return;
	for (int tone = 0; tone < 256; ++tone)
	{
		colours_[false][tone] = drawing->ColourOf(tone, false);
		colours_[true][tone] = drawing->ColourOf(tone, true);
	}
	glass_ = crt_glass::SharedLens(kSize, kSize, crt_glass::kRobotScreen);
	puffs_.resize(face::kSmokeLoopSteps);
	for (int step = 0; step < face::kSmokeLoopSteps; ++step)
	{
		if (stops_)
			return;
		face::Pose pose = usual;
		drawing->HoldStill(pose, step * face::kStepSeconds);
		drawing->DrawPuff(pose, puffs_[step]);
		smokeFrom_ = pose.smoke.from;
	}
	isReady_ = true;
}

void SmokeLoop::Free()
{
	stops_ = true;
	if (thread_.joinable())
		thread_.join();
	std::vector<face::SmokePuff>().swap(puffs_);
	stops_ = false;
	isReady_ = false;
}

PlacedSmoke SmokeLoop::Place(face::Point smokeFrom, int step, bool red) const
{
	PlacedSmoke smoke;
	smoke.step = step % face::kSmokeLoopSteps;
	smoke.right = static_cast<int>(floor((smokeFrom.x - smokeFrom_.x) / 2 + 0.5));
	smoke.down = static_cast<int>(floor((smokeFrom.y - smokeFrom_.y) / 2 + 0.5));
	smoke.red = red;
	return smoke;
}

RECT SmokeLoop::AreaOf(const PlacedSmoke& smoke) const
{
	const face::SmokePuff& puff = puffs_[smoke.step];
	const int left = puff.x + smoke.right;
	const int top = puff.y + smoke.down;
	return {InPicture(DownToGrid(left)), InPicture(DownToGrid(top)),
	        InPicture(DownToGrid(left + puff.width + kGrid - 1)), InPicture(DownToGrid(top + puff.height + kGrid - 1))};
}

void SmokeLoop::LayOver(const std::vector<uint8_t>& drawing, const PlacedSmoke& smoke, const RECT& area,
                        IDirect3DTexture9* texture)
{
	const int width = area.right - area.left;
	const int height = area.bottom - area.top;
	if (width <= 0 || height <= 0)
		return;
	const size_t rowBytes = static_cast<size_t>(width) * kBytesPerPoint;
	points_.resize(rowBytes * height);
	half_.resize(points_.size());
	for (int row = 0; row < height; ++row)
	{
		const size_t from = static_cast<size_t>(area.top + row) * kSize + area.left;
		memcpy(&points_[row * rowBytes], &drawing[from * kBytesPerPoint], rowBytes);
	}
	Blend(smoke, area);
	WriteWithCopies(texture, area);
	vegas_shaders::PictureIsWritten(texture);
}

// Lays the smoke over points_, which are that part of the drawing.
void SmokeLoop::Blend(const PlacedSmoke& smoke, const RECT& area)
{
	const face::SmokePuff& puff = puffs_[smoke.step];
	const uint32_t* colours = colours_[smoke.red];
	const crt_glass::Lens* glass = glass_.get();
	const int width = area.right - area.left;
	const int left = puff.x + smoke.right;
	const int top = puff.y + smoke.down;
	const int firstRow = (std::max)(0, static_cast<int>(area.top) - top);
	const int endRow = (std::min)(puff.height, static_cast<int>(area.bottom) - top);
	const int first = (std::max)(0, static_cast<int>(area.left) - left);
	const int end = (std::min)(puff.width, static_cast<int>(area.right) - left);
	for (int row = firstRow; row < endRow; ++row)
	{
		const uint8_t* from = &puff.points[static_cast<size_t>(row) * puff.width * 2];
		uint32_t* to = reinterpret_cast<uint32_t*>(points_.data()) +
		               static_cast<ptrdiff_t>(top + row - area.top) * width + (left - area.left);
		for (int x = first; x < end; ++x)
		{
			const uint32_t brightness = from[x * 2];
			const uint32_t cover = from[x * 2 + 1] + (from[x * 2 + 1] >> 7);  // up to 256
			if (!cover)
				continue;
			uint32_t colour = colours[brightness];
			if (glass)  // the drawing has it already
				colour = Dimmed(colour, glass->LightAt(left + x, top + row));
			to[x] = Over(to[x], colour, cover);
		}
	}
}

// Writes points_ into the texture, and the same half as large into each of the copies.
void SmokeLoop::WriteWithCopies(IDirect3DTexture9* texture, const RECT& area)
{
	int width = area.right - area.left;
	int height = area.bottom - area.top;
	for (int copy = 0;; ++copy)
	{
		const RECT part = {area.left >> copy, area.top >> copy, area.right >> copy, area.bottom >> copy};
		const size_t rowBytes = static_cast<size_t>(width) * kBytesPerPoint;
		D3DLOCKED_RECT locked;
		if (SUCCEEDED(texture->LockRect(copy, &locked, &part, 0)))
		{
			for (int row = 0; row < height; ++row)
				memcpy(static_cast<uint8_t*>(locked.pBits) + static_cast<size_t>(row) * locked.Pitch,
				       &points_[row * rowBytes], rowBytes);
			texture->UnlockRect(copy);
		}
		if (copy == kSmallestCopy)
			return;
		face::HalvePicture(points_.data(), width, height, half_.data());
		points_.swap(half_);
		width /= 2;
		height /= 2;
	}
}

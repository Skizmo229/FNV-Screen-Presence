// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See face_morph.h. The functions from Run() on belong to its own threads.
#include "face_morph.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include <emmintrin.h>

namespace
{
	constexpr int kBands = 6;  // a picture is drawn by so many threads at once
	constexpr int kPart = 256;  // places in a picture, and how much of one is seen, are counted in 256ths
	constexpr int kPartBits = 8;

	// Divides by kPart. Rounding down would darken the picture.
	inline __m128i DivideRounded(__m128i sums)
	{
		return _mm_srli_epi16(_mm_add_epi16(sums, _mm_set1_epi16(kPart / 2)), kPartBits);
	}

	inline __m128i Factor(int parts)
	{
		return _mm_set1_epi16(static_cast<short>(parts));
	}

	inline __m128i LoadTwoPixels(const uint8_t* pixels)
	{
		return _mm_unpacklo_epi8(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(pixels)), _mm_setzero_si128());
	}

	// The colour at a place between four pixels, as four numbers of 16 bits. x and y are in 256ths of a pixel.
	inline __m128i ColourAt(const PixelBuffer& picture, int width, int height, int x, int y)
	{
		x = std::min(std::max(x, 0), (width - 2) * kPart + kPart - 1);
		y = std::min(std::max(y, 0), (height - 2) * kPart + kPart - 1);
		const size_t rowLength = static_cast<size_t>(width) * kBytesPerPixel;
		const uint8_t* const place = picture.data() + (y >> kPartBits) * rowLength + (x >> kPartBits) * kBytesPerPixel;
		const int right = x & (kPart - 1);
		const int low = y & (kPart - 1);
		const __m128i upperPair = _mm_mullo_epi16(LoadTwoPixels(place), Factor(kPart - low));
		const __m128i lowerPair = _mm_mullo_epi16(LoadTwoPixels(place + rowLength), Factor(low));
		const __m128i pair = DivideRounded(_mm_add_epi16(upperPair, lowerPair));
		const __m128i leftPixel = _mm_mullo_epi16(pair, Factor(kPart - right));
		const __m128i rightPixel = _mm_mullo_epi16(_mm_unpackhi_epi64(pair, pair), Factor(right));
		return DivideRounded(_mm_add_epi16(leftPixel, rightPixel));
	}
}

FaceMorph::~FaceMorph()
{
	Close();
}

void FaceMorph::Begin(const PixelBuffer& from, const PixelBuffer& to, int width, int height)
{
	Close();
	from_ = from;
	to_ = to;
	width_ = width;
	height_ = height;
	busy_ = true;
	busyMark_.Set(true);
	stopRequested_ = false;
	thread_ = std::thread([this] { Run(); });
}

void FaceMorph::Close()
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		stopRequested_ = true;
	}
	changed_.notify_all();
	if (thread_.joinable())
		thread_.join();
	busy_ = false;
	busyMark_.Set(false);
	movementKnown_ = false;
	pictureReady_ = false;
	pictureOrdered_ = false;
}

bool FaceMorph::Busy() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return busy_;
}

bool FaceMorph::MovementKnown() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return movementKnown_;
}

float FaceMorph::FarthestPixels() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return movement_.farthestPixels;
}

float FaceMorph::MeanPixels() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return movement_.meanPixels;
}

void FaceMorph::Ask(const PixelBuffer& to, float way, float share)
{
	to_ = to;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		way_ = way;
		share_ = share;
		pictureOrdered_ = true;
		busy_ = true;
		busyMark_.Set(true);
	}
	changed_.notify_all();
}

bool FaceMorph::Take(PixelBuffer& picture)
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (!pictureReady_ || busy_)
		return false;
	picture.swap(picture_);
	pictureReady_ = false;
	return true;
}

void FaceMorph::Run()
{
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
	movement_ = FindFaceMovement(from_, to_, width_, height_);
	std::unique_lock<std::mutex> lock(mutex_);
	movementKnown_ = true;
	busy_ = false;
	busyMark_.Set(false);
	for (;;)
	{
		changed_.wait(lock, [this] { return stopRequested_ || pictureOrdered_; });
		if (stopRequested_)
			return;
		pictureOrdered_ = false;
		const float way = way_;
		const float share = share_;
		lock.unlock();
		Draw(way, share);
		lock.lock();
		pictureReady_ = true;
		busy_ = false;
		busyMark_.Set(false);
	}
}

void FaceMorph::Draw(float way, float share)
{
	picture_.resize(from_.size());
	std::vector<std::thread> helpers;
	for (int band = 1; band < kBands; ++band)
		helpers.emplace_back([=] { DrawRows(way, share, height_ * band / kBands, height_ * (band + 1) / kBands); });
	DrawRows(way, share, 0, height_ / kBands);
	for (std::thread& helper : helpers)
		helper.join();
}

// The movement at the height of this row, for each cell from the one left of the picture to the one right of it.
void FaceMorph::MovementAlongRow(int y, std::vector<float>& right, std::vector<float>& down) const
{
	const float cellY = (y + .5f) / FaceMovement::kCell - .5f;
	for (size_t i = 0; i < right.size(); ++i)
	{
		const float cellX = static_cast<float>(i) - 1;
		right[i] = movement_.right.Between(cellX, cellY);
		down[i] = movement_.down.Between(cellX, cellY);
	}
}

// Each pixel is a mix of two places: one in the first picture, from where it has moved here, and one in the second, to
// where it still has to go.
void FaceMorph::DrawRows(float way, float share, int firstRow, int endRow)
{
	const __m128i shareOfFrom = Factor(kPart - static_cast<int>(share * kPart));
	const __m128i shareOfTo = Factor(static_cast<int>(share * kPart));
	const float backwards = -way * kPart;
	const float forwards = (1 - way) * kPart;
	const int cells = movement_.right.Width();
	std::vector<float> right(cells + 2);
	std::vector<float> down(cells + 2);
	for (int y = firstRow; y < endRow; ++y)
	{
		MovementAlongRow(y, right, down);
		uint8_t* pixel = &picture_[static_cast<size_t>(y) * width_ * kBytesPerPixel];
		for (int x = 0; x < width_; ++x, pixel += kBytesPerPixel)
		{
			const float place = (x + .5f) / FaceMovement::kCell + .5f;
			const int cell = std::min(static_cast<int>(place), cells);
			const float part = place - cell;
			const float moveX = right[cell] + (right[cell + 1] - right[cell]) * part;
			const float moveY = down[cell] + (down[cell + 1] - down[cell]) * part;
			const __m128i old = ColourAt(from_, width_, height_, x * kPart + static_cast<int>(moveX * backwards),
			                             y * kPart + static_cast<int>(moveY * backwards));
			const __m128i coming = ColourAt(to_, width_, height_, x * kPart + static_cast<int>(moveX * forwards),
			                                y * kPart + static_cast<int>(moveY * forwards));
			const __m128i mixed =
				DivideRounded(_mm_add_epi16(_mm_mullo_epi16(old, shareOfFrom), _mm_mullo_epi16(coming, shareOfTo)));
			*reinterpret_cast<int*>(pixel) = _mm_cvtsi128_si32(_mm_packus_epi16(mixed, mixed));
		}
	}
}

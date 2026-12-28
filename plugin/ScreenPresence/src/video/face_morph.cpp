// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See face_morph.h. The functions from Run() on belong to its own threads.
#include "face_morph.h"

#include "easing.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include <emmintrin.h>

namespace
{
	constexpr int kBands = 6;  // a picture is drawn by so many threads at once
	constexpr int kPart = 256;  // places in a picture, and how much of one is seen, are counted in 256ths
	constexpr int kPartBits = 8;

	// Where Mr. House's eyes are when he waits, as parts of the width or height of his videos. The edge is soft: from
	// where they are for certain to where they aren't any more. His brows are outside, they frown with the rest.
	struct Stretch
	{
		double middle;
		double certainly;  // so far to both sides of the middle
		double atMost;
	};
	constexpr Stretch kEyesAcross = {0.485, 0.1, 0.13};
	constexpr Stretch kEyesDown = {0.46, 0.028, 0.055};

	// For each column or row of a picture, how much it belongs to a stretch, in 256ths.
	std::vector<int> BelongsTo(const Stretch& stretch, int size)
	{
		std::vector<int> parts(size);
		for (int i = 0; i < size; ++i)
		{
			const double away = fabs((i + .5) / size - stretch.middle);
			parts[i] = static_cast<int>(kPart * Ease((stretch.atMost - away) / (stretch.atMost - stretch.certainly)));
		}
		return parts;
	}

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

void FaceMorph::Begin(const PixelBuffer& from, const PixelBuffer& to, int width, int height, PixelBuffer later)
{
	Close();
	from_ = from;
	to_ = to;
	later_ = std::move(later);
	width_ = width;
	height_ = height;
	eyesAcross_ = BelongsTo(kEyesAcross, width);
	eyesDown_ = BelongsTo(kEyesDown, height);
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

float FaceMorph::MeanPixelsAfter() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return after_.meanPixels;
}

void FaceMorph::Ask(const PixelBuffer& to, float way, const Seen& seen, float ahead)
{
	to_ = to;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		order_ = {way, seen, ahead};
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
	after_ = FaceMovement();
	std::thread helper;
	if (later_.size() == to_.size())
		helper = std::thread([this] {
			after_ = FindFaceMovement(to_, later_, width_, height_);
			KeepOnlyTheHead(after_);
		});
	movement_ = FindFaceMovement(from_, to_, width_, height_);
	if (helper.joinable())
		helper.join();
	PixelBuffer().swap(later_);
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
		const Order order = order_;
		lock.unlock();
		Draw(order);
		lock.lock();
		pictureReady_ = true;
		busy_ = false;
		busyMark_.Set(false);
	}
}

void FaceMorph::Draw(const Order& order)
{
	picture_.resize(from_.size());
	std::vector<std::thread> helpers;
	for (int band = 1; band < kBands; ++band)
		helpers.emplace_back([=] { DrawRows(order, height_ * band / kBands, height_ * (band + 1) / kBands); });
	DrawRows(order, 0, height_ / kBands);
	for (std::thread& helper : helpers)
		helper.join();
}

// At the height of this row, for each cell from the one left of the picture to the one right of it.
void FaceMorph::OffsetsAlongRow(int y, const Order& order, std::vector<Offset>& toFrom,
                                std::vector<Offset>& toComing) const
{
	const float cellY = (y + .5f) / FaceMovement::kCell - .5f;
	const bool goesOn = order.ahead && after_.right.Width();
	for (size_t i = 0; i < toFrom.size(); ++i)
	{
		const float cellX = static_cast<float>(i) - 1;
		const float right = movement_.right.Between(cellX, cellY);
		const float down = movement_.down.Between(cellX, cellY);
		const float aheadRight = goesOn ? order.ahead * after_.right.Between(cellX, cellY) : 0;
		const float aheadDown = goesOn ? order.ahead * after_.down.Between(cellX, cellY) : 0;
		toFrom[i] = {kPart * (-order.way * right - aheadRight), kPart * (-order.way * down - aheadDown)};
		toComing[i] = {kPart * ((1 - order.way) * right - aheadRight), kPart * ((1 - order.way) * down - aheadDown)};
	}
}

// Each pixel is a mix of two places: one in the first picture, from where it has moved here, and one in the second, to
// where it still has to go. The eyes are where they were in the first one, so they keep their share while they move.
void FaceMorph::DrawRows(const Order& order, int firstRow, int endRow)
{
	const int shareOfFace = static_cast<int>(order.seen.face * kPart);
	const int eyesDiffer = static_cast<int>(order.seen.eyes * kPart) - shareOfFace;
	const int cells = movement_.right.Width();
	std::vector<Offset> toFrom(cells + 2);
	std::vector<Offset> toComing(cells + 2);
	const auto between = [](const Offset& left, const Offset& right, float part) {
		return Offset{left.right + (right.right - left.right) * part, left.down + (right.down - left.down) * part};
	};
	for (int y = firstRow; y < endRow; ++y)
	{
		OffsetsAlongRow(y, order, toFrom, toComing);
		uint8_t* pixel = &picture_[static_cast<size_t>(y) * width_ * kBytesPerPixel];
		for (int x = 0; x < width_; ++x, pixel += kBytesPerPixel)
		{
			const float place = (x + .5f) / FaceMovement::kCell + .5f;
			const int cell = std::min(static_cast<int>(place), cells);
			const float part = place - cell;
			const Offset fromHere = between(toFrom[cell], toFrom[cell + 1], part);
			const Offset comingHere = between(toComing[cell], toComing[cell + 1], part);
			const int fromX = x * kPart + static_cast<int>(fromHere.right);
			const int fromY = y * kPart + static_cast<int>(fromHere.down);
			int share = shareOfFace;
			if (eyesDiffer)
			{
				const int isEyes = eyesAcross_[std::clamp(fromX >> kPartBits, 0, width_ - 1)] *
				                   eyesDown_[std::clamp(fromY >> kPartBits, 0, height_ - 1)] / kPart;
				share += eyesDiffer * isEyes / kPart;
			}
			const __m128i old = ColourAt(from_, width_, height_, fromX, fromY);
			const __m128i coming = ColourAt(to_, width_, height_, x * kPart + static_cast<int>(comingHere.right),
			                                y * kPart + static_cast<int>(comingHere.down));
			const __m128i mixed =
				DivideRounded(_mm_add_epi16(_mm_mullo_epi16(old, Factor(kPart - share)),
			                                _mm_mullo_epi16(coming, Factor(share))));
			*reinterpret_cast<int*>(pixel) = _mm_cvtsi128_si32(_mm_packus_epi16(mixed, mixed));
		}
	}
}

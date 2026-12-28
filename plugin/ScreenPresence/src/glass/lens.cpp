// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See lens.h. The loop over the points is done for every picture of a video, so it works on two points at a time with
// SSE2 and whole numbers. The numbers that make the look were chosen by eye, in the game.
#include "lens.h"

#include <emmintrin.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <thread>
#include <vector>

namespace crt_glass
{
	namespace
	{
		constexpr float kFurthestAside = 1.4f;       // from further aside it looks the same as from there
		constexpr float kSlantStrengthLimit = 1.5f;  // a stronger glass changes no more than this from the side

		// Seen from 45 degrees the picture moves by this part of half the glass, towards the player.
		constexpr float kPictureShift = 0.055f;

		// Seen from 45 degrees the near edge is this much lighter, and the far one as much darker.
		constexpr float kSlantShade = 0.30f;

		// Where the light on the rim comes from, seen from the middle of the glass: from above, a little from the left.
		// When the player looks from 45 degrees, it has wandered this far towards them.
		constexpr float kLightRight = -0.5f;
		constexpr float kLightDown = -0.87f;
		constexpr float kLightFollowsRight = 1.3f;
		constexpr float kLightFollowsUp = 0.9f;
		constexpr float kShineFromAside = 0.6f;      // so much brighter when it's seen from the side
		constexpr float kShineSharpness = 1.5f;      // how fast it fades where the rim turns away from the light
		constexpr float kShineOpposite = 0.35f;      // how bright the rim is on the side away from the light
		constexpr float kNotZero = 1e-6f;

		// The colour of the rim is that of the middle of the picture: so much of the glass, every so many points.
		constexpr float kColorWidth = 0.6f;
		constexpr float kColorHeight = 0.5f;
		constexpr int kColorStride = 16;

		// A picture with more points than this is drawn by several threads.
		constexpr size_t kManyPoints = 1500000;
		constexpr int kThreads = 3;

		// Light is counted in 1/256; the slant can make a point up to 1.12 times as light as it is. The sum that runs
		// along a row counts each of those in 65536 steps.
		constexpr int kWhole = 256;
		constexpr int kMostLight = 287;
		constexpr int kMostLightWithGain = static_cast<int>(kMostLight * kMostGain) + 1;
		constexpr int kFineBits = 16;
		constexpr int kFine = 1 << kFineBits;

		constexpr int kDirections = 256;  // the rim's directions against the light, from opposite to facing it

		// For each number up to the greatest light: the number in all eight places of a register.
		struct Multipliers
		{
			alignas(16) __m128i of[kMostLightWithGain + 1];

			Multipliers()
			{
				for (int i = 0; i <= kMostLightWithGain; ++i)
					of[i] = _mm_set1_epi16(static_cast<short>(i));
			}
		};

		// 0 to 255 as 0 to 256.
		inline int Whole(uint8_t value)
		{
			return value + (value >> 7);
		}

		// upper * keep + lower * take, times 8, for two points in 16 bits per colour; keep and take add up to kSteps.
		inline __m128i MixRows(const __m128i& upper, const __m128i& lower, const __m128i& keep, const __m128i& take)
		{
			return _mm_srli_epi16(_mm_add_epi16(_mm_mullo_epi16(upper, keep), _mm_mullo_epi16(lower, take)), 2);
		}

		// Two points side by side of the picture from a place between its points, times 256, in 16 bits per colour.
		inline __m128i PairAt(const uint8_t* from, size_t rowBytes, int stepsRight, int stepsDown,
		                      const Multipliers& times)
		{
			const __m128i zero = _mm_setzero_si128();
			const __m128i upper = _mm_loadu_si128(reinterpret_cast<const __m128i*>(from));
			const __m128i lower = _mm_loadu_si128(reinterpret_cast<const __m128i*>(from + rowBytes));
			const __m128i& keepUpper = times.of[kSteps - stepsDown];
			const __m128i& takeLower = times.of[stepsDown];
			// four points between the two rows, then two between those
			const __m128i first =
				MixRows(_mm_unpacklo_epi8(upper, zero), _mm_unpacklo_epi8(lower, zero), keepUpper, takeLower);
			const __m128i last =
				MixRows(_mm_unpackhi_epi8(upper, zero), _mm_unpackhi_epi8(lower, zero), keepUpper, takeLower);
			const __m128i second = _mm_castpd_si128(_mm_shuffle_pd(_mm_castsi128_pd(first), _mm_castsi128_pd(last), 1));
			const __m128i pair = _mm_add_epi16(_mm_mullo_epi16(first, times.of[kSteps - stepsRight]),
			                                   _mm_mullo_epi16(second, times.of[stepsRight]));
			return _mm_adds_epu16(pair, _mm_set1_epi16(kWhole / 2 - 1));
		}
	}

	// What looking from the side changes in the picture.
	struct Lens::Slant
	{
		int shiftRight;      // how much further right in the picture each point comes from, in 1/kSteps of a point
		int shiftDown;
		float lighterRight;  // how much lighter the right and the lower edge are; negative: darker
		float lighterDown;
		int lightStep;       // how much lighter each pair of points is than the last one, in 1/kFine of 1/256
	};

	Lens::Lens(int width, int height, Kind kind, const Look& look) :
		width_(width),
		height_(height),
		kind_(kind),
		look_(look),
		tables_(MakeLensTables(width, height, kind, look))
	{
	}

	bool Lens::Fits(int width, int height, Kind kind, const Look& look) const
	{
		return width == width_ && height == height_ && kind == kind_ && look == look_;
	}

	void Lens::Draw(const uint8_t* picture, uint8_t* result, View view) const
	{
		view.fromRight = std::clamp(view.fromRight, -kFurthestAside, kFurthestAside);
		view.fromAbove = std::clamp(view.fromAbove, -kFurthestAside, kFurthestAside);
		DrawPicture(picture, result, view);
		DrawRim(picture, result, view);
	}

	Lens::Slant Lens::SlantOf(const View& view) const
	{
		const Shape& shape = ShapeOf(kind_);
		const float strength = (std::min)(kSlantStrengthLimit, look_.curve / 100.0f);
		Slant slant;
		slant.shiftRight =
			static_cast<int>(-kPictureShift * strength * view.fromRight * shape.halfWidth * width_ * kSteps);
		slant.shiftDown =
			static_cast<int>(kPictureShift * strength * view.fromAbove * shape.halfHeight * height_ * kSteps);
		slant.lighterRight = kSlantShade * strength * view.fromRight;
		slant.lighterDown = -kSlantShade * strength * view.fromAbove;
		slant.lightStep =
			static_cast<int>(slant.lighterRight * 2 / width_ / shape.halfWidth * tables_.gain * kWhole * kFine);
		return slant;
	}

	void Lens::DrawPicture(const uint8_t* picture, uint8_t* result, const View& view) const
	{
		const Slant slant = SlantOf(view);
		const int parts = static_cast<size_t>(width_) * height_ > kManyPoints ? kThreads : 1;
		std::vector<std::thread> helpers;
		for (int i = 1; i < parts; ++i)
			helpers.emplace_back([=] {
				DrawRows(picture, result, slant, height_ * i / parts, height_ * (i + 1) / parts);
			});
		DrawRows(picture, result, slant, 0, height_ / parts);
		for (std::thread& helper : helpers)
			helper.join();
	}

	void Lens::DrawRows(const uint8_t* picture, uint8_t* result, const Slant& slant, int firstRow, int endRow) const
	{
		const Shape& shape = ShapeOf(kind_);
		const Multipliers times;
		const __m128i zero = _mm_setzero_si128();
		const uint8_t* border = tables_.border.data();
		const size_t rowBytes = static_cast<size_t>(width_) * 4;
		const int lastX = (width_ - kPointsReadAcross) * kSteps;
		const int lastY = (height_ - kRowsRead) * kSteps;
		const int mostLight = static_cast<int>(kMostLight * tables_.gain);
		for (int y = firstRow; y < endRow; ++y)
		{
			const Source* sources = &tables_.sources[static_cast<size_t>(y) * (width_ / 2)];
			const uint8_t* glassLight = &tables_.glassLight[static_cast<size_t>(y) * width_];
			const int endPair = tables_.endPair[y];
			const int firstPair = (std::min)(tables_.firstPair[y], endPair);
			// how light the slant makes this place; 1 at the middle of the glass
			const float rowLight = 1 + slant.lighterRight * (0.5f / width_ - shape.middleX) / shape.halfWidth +
			                       slant.lighterDown * ((y + 0.5f) / height_ - shape.middleY) / shape.halfHeight;
			int slantLight = static_cast<int>(rowLight * tables_.gain * kWhole * kFine) + firstPair * slant.lightStep;
			uint8_t* to = result + static_cast<size_t>(y) * rowBytes;
			memset(to, 0, rowBytes);  // beyond the glass it's black
			to += static_cast<size_t>(firstPair) * 8;
			for (int pair = firstPair; pair < endPair; ++pair)
			{
				const int fromX = (std::min)((std::max)(sources[pair].x + slant.shiftRight, 0), lastX);
				const int fromY = (std::min)((std::max)(sources[pair].y + slant.shiftDown, 0), lastY);
				const size_t from = static_cast<size_t>(fromY >> kStepBits) * width_ + (fromX >> kStepBits);
				const __m128i colors =
					PairAt(picture + from * 4, rowBytes, fromX & (kSteps - 1), fromY & (kSteps - 1), times);
				const int light = (std::min)((std::max)(slantLight >> kFineBits, 0), mostLight) * Whole(border[from]);
				const int first = Whole(glassLight[pair * 2]) * light >> kFineBits;
				const int second = Whole(glassLight[pair * 2 + 1]) * light >> kFineBits;
				const __m128i lit = _mm_mulhi_epu16(colors, _mm_unpacklo_epi64(times.of[first], times.of[second]));
				_mm_storel_epi64(reinterpret_cast<__m128i*>(to), _mm_packus_epi16(lit, zero));
				to += 8;
				slantLight += slant.lightStep;
			}
		}
	}

	// Adds the light on the rim: brightest where the rim faces the light, and a little on the opposite side.
	void Lens::DrawRim(const uint8_t* picture, uint8_t* result, const View& view) const
	{
		const Color color = RimColor(picture);
		float lightRight = kLightRight + kLightFollowsRight * view.fromRight;
		float lightDown = kLightDown - kLightFollowsUp * view.fromAbove;
		const float length = hypotf(lightRight, lightDown) + kNotZero;
		lightRight /= length;
		lightDown /= length;
		const float brightness = 1 + kShineFromAside * (std::min)(1.f, hypotf(view.fromRight, view.fromAbove));
		int shines[kDirections];
		for (int i = 0; i < kDirections; ++i)
		{
			const float facing = static_cast<float>(i - kDirections / 2) / kFullFacing;
			const float shine =
				facing > 0 ? powf((std::min)(1.f, facing), kShineSharpness) : kShineOpposite * facing * facing;
			shines[i] = static_cast<int>(kWhole * brightness * shine);
		}
		const int right = static_cast<int>(lightRight * kWhole);
		const int down = static_cast<int>(lightDown * kWhole);
		for (const RimPoint& point : tables_.rim)
		{
			const int facing = (point.facingRight * right + point.facingDown * down) / kWhole + kDirections / 2;
			const int light = shines[std::clamp(facing, 0, kDirections - 1)] * point.brightness / kWhole;
			uint8_t* to = result + static_cast<size_t>(point.index) * 4;
			for (int i = 0; i < 3; ++i)
				to[i] = static_cast<uint8_t>((std::min)(255, to[i] + color[i] * light / kWhole));
		}
	}

	// The rim shines in the colour of the picture itself: red in an alert, and not at all when the screen is off.
	Lens::Color Lens::RimColor(const uint8_t* picture) const
	{
		const Shape& shape = ShapeOf(kind_);
		const float endX = (shape.middleX + shape.halfWidth * kColorWidth) * width_;
		const float endY = (shape.middleY + shape.halfHeight * kColorHeight) * height_;
		const int beginX = static_cast<int>((shape.middleX - shape.halfWidth * kColorWidth) * width_);
		const int beginY = static_cast<int>((shape.middleY - shape.halfHeight * kColorHeight) * height_);
		uint32_t sums[3] = {};
		uint32_t count = 0;
		for (int y = beginY; y < endY; y += kColorStride)
			for (int x = beginX; x < endX; x += kColorStride)
			{
				const uint8_t* from = picture + (static_cast<size_t>(y) * width_ + x) * 4;
				for (int i = 0; i < 3; ++i)
					sums[i] += from[i];
				++count;
			}
		const float brightest = (std::max)(1.f, static_cast<float>((std::max)({sums[0], sums[1], sums[2]})) / count);
		const float scale = shape.rimBrightness * (std::min)(1.f, brightest / shape.fullShineAt) / brightest / count;
		Color color;
		for (int i = 0; i < 3; ++i)
			color[i] = static_cast<int>((std::min)(255.f, sums[i] * scale));
		return color;
	}
}

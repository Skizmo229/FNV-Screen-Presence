// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See torn_picture.h. It is drawn on the game's own thread, about 30 times a second while a glitch lasts, so it only
// copies rows and mixes them with static that is ready, four pixels at a time.
#include "torn_picture.h"

#include "../util/random.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <emmintrin.h>

namespace
{
	constexpr int kGrainPixels = 1 << 16;
	constexpr int kWidestGrain = 4;       // pixels
	constexpr float kGrainContrast = 1.7f;  // more dark grains than light ones
	constexpr float kGrainBlue = 0.62f;   // static in the colour of Mr. House's screen
	constexpr float kGrainGreen = 0.92f;
	constexpr float kGrainRed = 0.60f;

	constexpr int kBarPart = 12;          // the dark bar between two pictures that roll by: 1/12 of their height
	constexpr float kBarSnow = 0.35f;
	constexpr float kMostSnow = 0.94f;    // something of the picture is always left
	constexpr float kMostDimming = 0.22f;

	constexpr int kFactorBits = 7;        // factors are counted in 128ths, so that a sum of two fits into 16 bits
	constexpr int kFactorOne = 1 << kFactorBits;

	inline __m128i Factor(float part)
	{
		return _mm_set1_epi16(static_cast<short>(part * kFactorOne));
	}

	// Two pixels, given as 16-bit numbers.
	inline __m128i Mix(__m128i picture, __m128i light, __m128i noise, __m128i snow)
	{
		const __m128i sum = _mm_add_epi16(_mm_mullo_epi16(picture, light), _mm_mullo_epi16(noise, snow));
		return _mm_srli_epi16(sum, kFactorBits);
	}
}

void TornPicture::Draw(const PixelBuffer& clean, PixelBuffer& torn, int width, int height, Kind kind,
                       float strength, float rolled)
{
	if (grain_.empty())
		MakeGrain();
	torn.resize(clean.size());
	const size_t rowLength = static_cast<size_t>(width) * kBytesPerPixel;
	const int bar = kind == kRolls ? height / kBarPart : 0;
	const int down = static_cast<int>((rolled - floorf(rolled)) * (height + bar));
	const float dimmed = 1 - strength * RandomBetween(0, kMostDimming);
	for (int y = 0; y < height;)
	{
		Band band = NextBand(width, height, kind, strength);
		band.light *= dimmed;
		for (const int end = std::min(height, y + band.rows); y < end; ++y)
		{
			uint8_t* const row = &torn[y * rowLength];
			const int from = (y + down) % (height + bar);
			if (from >= height)
			{
				memset(row, 0, rowLength);
				MixWithStatic(row, width, 0, kBarSnow);
				continue;
			}
			const uint8_t* const cleanRow = &clean[from * rowLength];
			const size_t aside = band.aside * kBytesPerPixel;
			memcpy(row, cleanRow + aside, rowLength - aside);
			memcpy(row + rowLength - aside, cleanRow, aside);
			MixWithStatic(row, width, band.light * (1 - band.snow), band.snow);
		}
	}
}

// Most bands are thin and hardly disturbed; some are thrown far aside, more of them the stronger it is.
TornPicture::Band TornPicture::NextBand(int width, int height, Kind kind, float strength)
{
	Band band;
	const bool tall = RandomBetween(0, 1) < 0.35f;
	const float part = tall ? RandomBetween(0.04f, 0.13f) : RandomBetween(0.004f, 0.035f);
	band.rows = std::max(2, static_cast<int>(height * part));
	const bool thrown = RandomBetween(0, 1) < strength * (kind == kSlips ? 0.5f : 0.14f);
	const float side = RandomBetween(0, 1) < 0.5f ? -1.f : 1.f;
	const float distance = thrown ? RandomBetween(0.05f, 0.24f) : RandomBetween(0, kind == kSlips ? 0.014f : 0.006f);
	const int aside = static_cast<int>(width * strength * side * distance);
	band.aside = (aside % width + width) % width;
	const float snow = kind == kStatic ? RandomBetween(0.45f, 1.05f) :
	                   thrown          ? RandomBetween(0.15f, 0.45f) :
	                                     RandomBetween(0, 0.12f);
	band.snow = std::clamp(strength * snow, 0.f, kMostSnow);
	band.light = thrown ? RandomBetween(0.7f, 1.15f) : 1;
	return band;
}

// row = row * light + static * snow
void TornPicture::MixWithStatic(uint8_t* row, int width, float light, float snow)
{
	if (light > 0.995f && light < 1.005f && snow < 0.01f)
		return;
	const uint32_t firstGrain = Random() % static_cast<uint32_t>(kGrainPixels - width);
	const uint8_t* const grain = &grain_[firstGrain * kBytesPerPixel];
	const __m128i lightFactor = Factor(light);
	const __m128i snowFactor = Factor(snow);
	const __m128i zero = _mm_setzero_si128();
	int x = 0;
	for (; x + 4 <= width; x += 4)
	{
		__m128i* const place = reinterpret_cast<__m128i*>(row + x * kBytesPerPixel);
		const __m128i old = _mm_loadu_si128(place);
		const __m128i noise = _mm_loadu_si128(reinterpret_cast<const __m128i*>(grain + x * kBytesPerPixel));
		const __m128i left = Mix(_mm_unpacklo_epi8(old, zero), lightFactor, _mm_unpacklo_epi8(noise, zero), snowFactor);
		const __m128i right =
			Mix(_mm_unpackhi_epi8(old, zero), lightFactor, _mm_unpackhi_epi8(noise, zero), snowFactor);
		_mm_storeu_si128(place, _mm_packus_epi16(left, right));
	}
	for (; x < width; ++x)
		for (int colour = 0; colour < 3; ++colour)
		{
			const size_t i = x * kBytesPerPixel + colour;
			row[i] = static_cast<uint8_t>(std::min(255.f, row[i] * light + grain[i] * snow));
		}
}

void TornPicture::MakeGrain()
{
	random_ = RandomSource()();
	grain_.resize(kGrainPixels * kBytesPerPixel);
	int left = 0;  // so many more pixels belong to this grain
	int light = 0;
	for (int i = 0; i < kGrainPixels; ++i)
	{
		if (left == 0)
		{
			left = 1 + Random() % kWidestGrain;
			light = static_cast<int>(255 * powf((Random() & 0xFFFF) / 65535.f, kGrainContrast));
		}
		--left;
		uint8_t* const pixel = &grain_[i * kBytesPerPixel];
		pixel[0] = static_cast<uint8_t>(light * kGrainBlue);
		pixel[1] = static_cast<uint8_t>(light * kGrainGreen);
		pixel[2] = static_cast<uint8_t>(light * kGrainRed);
		pixel[3] = 255;
	}
}

// A linear congruential generator: its numbers need not be good, only quick.
uint32_t TornPicture::Random()
{
	random_ = random_ * 1664525u + 1013904223u;
	return random_ >> 8;
}

float TornPicture::RandomBetween(float from, float to)
{
	return from + (to - from) * (Random() & 0xFFFF) / 65535.f;
}

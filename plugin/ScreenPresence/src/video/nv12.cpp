// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See nv12.h. This runs for every picture of every video, so eight pixels are done at a time with SSE2; what is left of
// a row is done one by one, with the same sums.
//
// The colours are those of BT.709 with limited range, which is what x264 writes for HD. In 256ths:
//
//     blue  = 298 (Y - 16) + 541 (U - 128)
//     green = 298 (Y - 16) -  55 (U - 128) - 136 (V - 128)
//     red   = 298 (Y - 16)                 + 459 (V - 128)
#include "nv12.h"

#include "pixels.h"

#include <emmintrin.h>

namespace
{
	constexpr short kBlack = 16;      // the brightness of black
	constexpr short kColourless = 128;
	constexpr short kLight = 298;
	constexpr short kBlueFromU = 541;
	constexpr short kGreenFromU = -55;
	constexpr short kGreenFromV = -136;
	constexpr short kRedFromV = 459;
	constexpr int kHalf = 128;        // so that dividing by 256 rounds
	constexpr int kShift = 8;

	constexpr UINT32 kAtOnce = 8;     // pixels

	// Two factors by turns, for _mm_madd_epi16.
	inline __m128i Factors(short first, short second)
	{
		return _mm_set_epi16(second, first, second, first, second, first, second, first);
	}

	// Eight bytes as numbers of 16 bits, less an offset.
	inline __m128i LoadEight(const uint8_t* bytes, short offset)
	{
		const __m128i eight = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(bytes));
		return _mm_sub_epi16(_mm_unpacklo_epi8(eight, _mm_setzero_si128()), _mm_set1_epi16(offset));
	}

	inline __m128i DivideRounded(__m128i sums)
	{
		return _mm_srai_epi32(_mm_add_epi32(sums, _mm_set1_epi32(kHalf)), kShift);
	}

	// first * firstFactor + second * secondFactor, in 256ths, for eight pixels.
	inline __m128i WeightedSum(__m128i first, __m128i second, __m128i factors)
	{
		const __m128i left = _mm_madd_epi16(_mm_unpacklo_epi16(first, second), factors);
		const __m128i right = _mm_madd_epi16(_mm_unpackhi_epi16(first, second), factors);
		return _mm_packs_epi32(DivideRounded(left), DivideRounded(right));
	}

	// The same with a third number.
	inline __m128i WeightedSum(__m128i first, __m128i second, __m128i factors, __m128i third, __m128i thirdFactor)
	{
		const __m128i zero = _mm_setzero_si128();
		const __m128i left = _mm_add_epi32(_mm_madd_epi16(_mm_unpacklo_epi16(first, second), factors),
		                                   _mm_madd_epi16(_mm_unpacklo_epi16(third, zero), thirdFactor));
		const __m128i right = _mm_add_epi32(_mm_madd_epi16(_mm_unpackhi_epi16(first, second), factors),
		                                    _mm_madd_epi16(_mm_unpackhi_epi16(third, zero), thirdFactor));
		return _mm_packs_epi32(DivideRounded(left), DivideRounded(right));
	}

	inline void ConvertEight(const uint8_t* brightness, const uint8_t* colour, uint8_t* pixels)
	{
		const __m128i light = LoadEight(brightness, kBlack);
		const __m128i pairs = LoadEight(colour, kColourless);  // U and V by turns, each pair for two pixels
		constexpr int kFirstOfPair = _MM_SHUFFLE(2, 2, 0, 0);
		constexpr int kSecondOfPair = _MM_SHUFFLE(3, 3, 1, 1);
		const __m128i u = _mm_shufflehi_epi16(_mm_shufflelo_epi16(pairs, kFirstOfPair), kFirstOfPair);
		const __m128i v = _mm_shufflehi_epi16(_mm_shufflelo_epi16(pairs, kSecondOfPair), kSecondOfPair);
		const __m128i red = WeightedSum(light, v, Factors(kLight, kRedFromV));
		const __m128i blue = WeightedSum(light, u, Factors(kLight, kBlueFromU));
		const __m128i green = WeightedSum(light, v, Factors(kLight, kGreenFromV), u, Factors(kGreenFromU, 0));
		const __m128i blueGreen = _mm_unpacklo_epi8(_mm_packus_epi16(blue, blue), _mm_packus_epi16(green, green));
		const __m128i redOpaque = _mm_unpacklo_epi8(_mm_packus_epi16(red, red), _mm_set1_epi8(-1));
		__m128i* to = reinterpret_cast<__m128i*>(pixels);
		_mm_storeu_si128(to, _mm_unpacklo_epi16(blueGreen, redOpaque));
		_mm_storeu_si128(to + 1, _mm_unpackhi_epi16(blueGreen, redOpaque));
	}

	inline uint8_t ToByte(int sum)
	{
		const int value = (sum + kHalf) >> kShift;
		return static_cast<uint8_t>(value < 0 ? 0 : value > 255 ? 255 : value);
	}

	inline void ConvertOne(uint8_t brightness, const uint8_t* colour, uint8_t* pixel)
	{
		const int light = kLight * (brightness - kBlack);
		const int u = colour[0] - kColourless;
		const int v = colour[1] - kColourless;
		pixel[0] = ToByte(light + kBlueFromU * u);
		pixel[1] = ToByte(light + kGreenFromU * u + kGreenFromV * v);
		pixel[2] = ToByte(light + kRedFromV * v);
		pixel[3] = 255;
	}
}

void ConvertNv12(const Nv12Picture& picture, uint8_t* pixels)
{
	const ptrdiff_t brightnessRows = picture.brightnessRows;
	const uint8_t* const colourPlane = picture.firstRow + brightnessRows * picture.pitch;
	for (UINT32 y = 0; y < picture.height; ++y)
	{
		const ptrdiff_t row = picture.top + y;
		const uint8_t* const brightness = picture.firstRow + row * picture.pitch + picture.left;
		const uint8_t* const colour = colourPlane + row / 2 * picture.pitch + (picture.left & ~1u);
		uint8_t* const to = pixels + size_t{y} * picture.width * kBytesPerPixel;
		UINT32 x = 0;
		for (; x + kAtOnce <= picture.width; x += kAtOnce)
			ConvertEight(brightness + x, colour + x, to + x * kBytesPerPixel);
		for (; x < picture.width; ++x)
			ConvertOne(brightness[x], colour + (x & ~1u), to + x * kBytesPerPixel);
	}
}

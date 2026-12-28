// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See smaller_copies.h.
#include "smaller_copies.h"

#include <emmintrin.h>

namespace face
{
size_t BytesWithCopies(int size)
{
	size_t bytes = 0;
	for (; size; size /= 2)
		bytes += static_cast<size_t>(size) * size * kBytesPerPoint;
	return bytes;
}

void MakeSmallerCopies(uint8_t* picture, int size)
{
	for (; size > 1; size /= 2)
	{
		uint8_t* half = picture + static_cast<size_t>(size) * size * kBytesPerPoint;
		HalvePicture(picture, size, size, half);
		picture = half;
	}
}

size_t BytesOfLevels(int width, int height, int levels)
{
	size_t bytes = 0;
	for (int level = 0; level < levels; ++level)
		bytes += static_cast<size_t>(width >> level) * (height >> level) * kBytesPerPoint;
	return bytes;
}

void MakeSmallerCopies(uint8_t* picture, int width, int height, int levels)
{
	for (; levels > 1; --levels)
	{
		uint8_t* half = picture + static_cast<size_t>(width) * height * kBytesPerPoint;
		HalvePicture(picture, width, height, half);
		picture = half;
		width /= 2;
		height /= 2;
	}
}

// Each point is the mean of four.
void HalvePicture(const uint8_t* picture, int width, int height, uint8_t* half)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i two = _mm_set1_epi16(2);
	for (int y = 0; y < height / 2; ++y)
	{
		const uint8_t* upper = picture + static_cast<size_t>(y) * 2 * width * kBytesPerPoint;
		const uint8_t* lower = upper + static_cast<size_t>(width) * kBytesPerPoint;
		for (int x = 0; x < width / 2; ++x, upper += 8, lower += 8, half += 4)
		{
			__m128i sum = _mm_add_epi16(
				_mm_unpacklo_epi8(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(upper)), zero),
				_mm_unpacklo_epi8(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(lower)), zero));
			sum = _mm_add_epi16(_mm_add_epi16(sum, _mm_srli_si128(sum, 8)), two);
			const __m128i mean = _mm_srli_epi16(sum, 2);
			*reinterpret_cast<int*>(half) = _mm_cvtsi128_si32(_mm_packus_epi16(mean, zero));
		}
	}
}
}

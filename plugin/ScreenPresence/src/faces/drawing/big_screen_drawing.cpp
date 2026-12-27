// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See big_screen_drawing.h.
#include "big_screen_drawing.h"

#include "../../glass/behind_glass.h"
#include "smaller_copies.h"

#include <algorithm>
#include <cmath>

namespace face
{
void DrawOnBigScreen(const FaceFile& face, const Canvas& upright, const Head& head, double brightness,
                     std::vector<uint8_t>& picture)
{
	const BigScreen& screen = face.bigScreen;
	const Point lean = face.leanPoint;
	const PointMixer& mixer = PointMixer::Shared();
	picture.resize(static_cast<size_t>(screen.width) * screen.height * kBytesPerPoint);
	// one step to the right on the screen, in the upright drawing
	const double cosine = cos(head.leanDegrees * kPi / 180) / screen.size;
	const double sine = sin(head.leanDegrees * kPi / 180) / screen.size;
	const int stepU = static_cast<int>(floor(cosine * kFractionOne + 0.5));
	const int stepV = static_cast<int>(floor(-sine * kFractionOne + 0.5));
	const int stride = upright.Stride();
	const float sameTone = static_cast<float>(65535 / (256 * screen.sameTone));
	const float usualLight = static_cast<float>(brightness);
	// from the point that he leans around to the screen's left edge
	const double left = -screen.middleOnIt.x - head.right * screen.size +
	                    (screen.middleOfFace.x - lean.x) * screen.size;
	for (int y = 0; y < screen.height; ++y)
	{
		const double down = y - screen.middleOnIt.y - head.down * screen.size +
		                    (screen.middleOfFace.y - lean.y) * screen.size;
		// where the first point of the row is in the upright drawing: far outside of it, on so large a picture
		const double startU = left * cosine + down * sine + lean.x - upright.X();
		const double startV = -left * sine + down * cosine + lean.y - upright.Y();
		long long u = static_cast<long long>(floor(startU * kFractionOne));
		long long v = static_cast<long long>(floor(startV * kFractionOne));
		const uint8_t* own = screen.picture + static_cast<size_t>(y) * screen.width * 3;
		uint32_t* to = reinterpret_cast<uint32_t*>(picture.data()) + static_cast<size_t>(y) * screen.width;
		for (int x = 0; x < screen.width; ++x, u += stepU, v += stepV, own += 3)
		{
			const int column = static_cast<int>(u >> kFractionBits);
			const int line = static_cast<int>(v >> kFractionBits);
			float light = usualLight;
			if (static_cast<unsigned>(column) < static_cast<unsigned>(upright.Width() - 1) &&
			    static_cast<unsigned>(line) < static_cast<unsigned>(upright.Height() - 1))
			{
				const uint16_t* point =
					upright.Points() + static_cast<size_t>(line) * stride + column * kNumbersPerPoint;
				if (CoversAny(point, stride))
				{
					const uint32_t mixed =
						mixer.Mix(point, stride, static_cast<int>(u & 0xFFFF), static_cast<int>(v & 0xFFFF));
					light *= (kOpaque - (mixed >> 16) + (mixed & 0xFFFF) * sameTone) / kOpaque;
				}
			}
			const auto lit = [&](int colour) {
				return static_cast<uint32_t>((std::min)(255.0f, own[colour] * light + 0.5f));
			};
			to[x] = 0xFF000000 | lit(2) << 16 | lit(1) << 8 | lit(0);
		}
	}
}

void PutBigGlassInFront(const BigScreen& screen, const std::vector<uint8_t>& picture, const crt_glass::View& view,
                        std::vector<uint8_t>& seen)
{
	size_t bytes = 0;
	for (int level = 0; level < kBigScreenLevels; ++level)
		bytes += static_cast<size_t>(screen.width >> level) * (screen.height >> level) * kBytesPerPoint;
	seen.resize(bytes);
	crt_glass::PutBehindGlass(picture, seen.data(), screen.width, screen.height, crt_glass::kBigScreen, view);
	uint8_t* larger = seen.data();
	for (int level = 0; level + 1 < kBigScreenLevels; ++level)
	{
		const int width = screen.width >> level;
		const int height = screen.height >> level;
		uint8_t* smaller = larger + static_cast<size_t>(width) * height * kBytesPerPoint;
		HalvePicture(larger, width, height, smaller);
		larger = smaller;
	}
}
}

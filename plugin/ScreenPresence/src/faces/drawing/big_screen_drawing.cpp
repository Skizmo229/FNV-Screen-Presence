// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See big_screen_drawing.h.
#include "big_screen_drawing.h"

#include "../../glass/behind_glass.h"
#include "screen_colours.h"
#include "smaller_copies.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace face
{
namespace
{
	// This screen shows its picture as it is, but the tables of the colours are made for those of the robots, which show
	// a grey of 121 as light as they can.
	constexpr double kRobotsLightest = 121.0 / 255;

	// Shows a picture in one other colour.
	class Recolouring
	{
	public:
		explicit Recolouring(const ScreenColour& screen) : isNeeded_(!screen.isUsual)
		{
			for (int grey = 0; isNeeded_ && grey < 256; ++grey)
				colours_[grey] = Packed(ShownFor(grey * kRobotsLightest, screen), 1 / kRobotsLightest);
		}

		void Apply(uint32_t* row, int count) const
		{
			if (!isNeeded_)
				return;
			for (int x = 0; x < count; ++x)
			{
				// how light it is, as GreyOf says it, times 256
				const uint32_t light = 77 * (row[x] >> 16 & 0xFF) + 150 * (row[x] >> 8 & 0xFF) + 29 * (row[x] & 0xFF);
				row[x] = colours_[light >> 8];
			}
		}

	private:
		bool isNeeded_;
		std::array<uint32_t, 256> colours_ = {};
	};
}

void DrawOnBigScreen(const FaceFile& face, const Canvas& upright, const Head& head, const FaceLook& look,
                     std::vector<uint8_t>& picture)
{
	const BigScreen& screen = face.bigScreen;
	const Point lean = face.leanPoint;
	const PointMixer& mixer = PointMixer::Shared();
	const Recolouring recolouring(look.colour);
	picture.resize(static_cast<size_t>(screen.width) * screen.height * kBytesPerPoint);
	// one step to the right on the screen, in the upright drawing
	const double cosine = cos(head.leanDegrees * kPi / 180) / screen.size;
	const double sine = sin(head.leanDegrees * kPi / 180) / screen.size;
	const int stepU = static_cast<int>(floor(cosine * kFractionOne + 0.5));
	const int stepV = static_cast<int>(floor(-sine * kFractionOne + 0.5));
	const int stride = upright.Stride();
	const float sameTone = static_cast<float>(65535 / (256 * screen.sameTone));
	const float usualLight = static_cast<float>(look.brightness);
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
		recolouring.Apply(to, screen.width);
	}
}

void PutBigGlassInFront(const BigScreen& screen, const std::vector<uint8_t>& picture, const crt_glass::View& view,
                        std::vector<uint8_t>& seen)
{
	seen.resize(BytesOfLevels(screen.width, screen.height, kBigScreenLevels));
	crt_glass::PutBehindGlass(picture, seen.data(), screen.width, screen.height, crt_glass::kBigScreen, view);
	MakeSmallerCopies(seen.data(), screen.width, screen.height, kBigScreenLevels);
}
}

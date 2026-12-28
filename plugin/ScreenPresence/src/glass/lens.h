// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Draws a picture as it looks through the curved glass: bent outwards, darker towards the edge, with a dark border a
// little inside the frame, light on the rim, and scan lines. Each of the two can be missing (Look). Seen from the side,
// the picture moves behind the thick glass, the far side gets darker, and the light on the rim wanders. SharedLens() in
// behind_glass.h gives the lenses out.
#pragma once

#include "lens_tables.h"
#include "picture_view.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace crt_glass
{
	class Lens
	{
	public:
		// For pictures of that size; width is an even number.
		Lens(int width, int height, Kind kind, const Look& look);

		Kind GlassKind() const { return kind_; }
		const Look& GlassLook() const { return look_; }

		// Whether it is the lens for this.
		bool Fits(int width, int height, Kind kind, const Look& look) const;

		// How much of the light of a point is left, seen from the front; 255 = all of it. With scan lines it can be more.
		uint32_t LightAt(int x, int y) const
		{
			const size_t index = static_cast<size_t>(y) * width_ + x;
			return static_cast<uint32_t>(tables_.glassLight[index] * tables_.border[index] / 255 * tables_.gain);
		}

		// Draws the picture as it looks through the glass from there; view.roll isn't used here. Both are BGRX, of the
		// lens's size, and not the same memory. Any thread; a big picture is drawn by three.
		void Draw(const uint8_t* picture, uint8_t* result, View view = {}) const;

	private:
		struct Slant;
		using Color = std::array<int, 3>;  // blue, green, red

		Slant SlantOf(const View& view) const;
		void DrawPicture(const uint8_t* picture, uint8_t* result, const View& view) const;
		void DrawRows(const uint8_t* picture, uint8_t* result, const Slant& slant, int firstRow, int endRow) const;
		void DrawRim(const uint8_t* picture, uint8_t* result, const View& view) const;
		Color RimColor(const uint8_t* picture) const;

		int width_;
		int height_;
		Kind kind_;
		Look look_;
		LensTables tables_;
	};
}

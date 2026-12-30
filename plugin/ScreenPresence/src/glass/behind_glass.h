// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The curved glass over one picture, as strong as the settings say: what the faces (faces/), the smoke, the snow, and
// the thread for the videos (glass_worker.h) use. Any thread.
#pragma once

#include "lens.h"
#include "picture_view.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace crt_glass
{
	// The lens for pictures of that size, shared by all who ask for it. Null if this glass doesn't change a picture, if
	// width is an odd number, or if the picture is larger than kMostPoints (lens_tables.h). The first of a size and look
	// has to be made, which takes up to a few tenths of a second.
	std::shared_ptr<const Lens> SharedLens(int width, int height, Kind kind);

	// Draws the picture behind the glass, rolled and seen as view says; if there is none, only rolled. A robot's glass
	// has the cracks of the view in any case. Both are BGRX and not the same memory. picture may be longer than width x
	// height points: the rest is ignored.
	void PutBehindGlass(const std::vector<uint8_t>& picture, uint8_t* result, int width, int height, Kind kind,
	                    const View& view = {});
}

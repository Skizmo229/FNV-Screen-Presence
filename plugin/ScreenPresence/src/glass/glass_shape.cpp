// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See glass_shape.h.
#include "glass_shape.h"

#include <atomic>

namespace crt_glass
{
	namespace
	{
		// The places and the roundness are measured in the game's models; the rim is chosen by eye.
		constexpr Shape kShapes[kKinds] = {
			// middle        half the size   round  rim: width, brightness, full shine at
			{0.507f, 0.481f, 0.479f, 0.375f, 3.3f, 0.095f, 122, 60},  // kRobotScreen
			{0.495f, 0.499f, 0.476f, 0.486f, 9, 0.05f, 250, 45},      // kBigScreen
		};

		std::atomic<int> g_strengthPercent[kKinds];
	}

	const Shape& ShapeOf(Kind kind)
	{
		return kShapes[kind];
	}

	int StrengthPercent(Kind kind)
	{
		return g_strengthPercent[kind];
	}

	void SetStrengthPercent(Kind kind, int percent)
	{
		g_strengthPercent[kind] = percent;
	}
}

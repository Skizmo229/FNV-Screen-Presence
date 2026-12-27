// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See crackles.h.
#include "crackles.h"

#include "../util/shuffle_bag.h"

int NextCrackle()
{
	static ShuffleBag crackles;
	return crackles.Draw((1u << kCrackles) - 1);
}

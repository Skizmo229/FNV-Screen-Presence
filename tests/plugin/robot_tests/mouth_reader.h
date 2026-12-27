// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Tells how far a mouth is open: by how much it differs from the mouths with which that robot waits, wherever the head
// has moved it.
#pragma once

#include "shared/picture.h"

#include <utility>
#include <vector>

class MouthReader
{
public:
	// mouth: where it is while the head is upright. every: see picture.h.
	MouthReader(const RECT& mouth, Channel channel, const Shift& headMoves, int every);

	// These are what the robot looks like while it says nothing.
	void SetWaitingPictures(std::vector<Picture> pictures) { waiting_ = std::move(pictures); }

	// About 0 for a mouth that waits; the more it is open, the more. 0 as well while there is nothing to compare with.
	double Opening(const Picture& seen) const;

private:
	RECT mouth_;
	Channel channel_;
	Shift headMoves_;
	int every_;
	std::vector<Picture> waiting_;
};

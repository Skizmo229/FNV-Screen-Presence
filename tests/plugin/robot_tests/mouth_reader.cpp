// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See mouth_reader.h.
#include "mouth_reader.h"

MouthReader::MouthReader(const RECT& mouth, Channel channel, const Shift& headMoves, int every) :
	mouth_(mouth), channel_(channel), headMoves_(headMoves), every_(every)
{
}

double MouthReader::Opening(const Picture& seen) const
{
	if (waiting_.empty())
		return 0;
	double smallest = 255;
	for (const Picture& picture : waiting_)
		smallest = SmallestDifference(seen, picture, channel_, mouth_, headMoves_, every_, smallest);
	return smallest;
}

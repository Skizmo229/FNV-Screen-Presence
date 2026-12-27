// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Draws smoke: a ribbon that rises from the end of a cigarette or cigar, sways, curls and fades, or the steam of a hot
// mug.
#pragma once

#include "../pose.h"
#include "sprite_painting.h"

#include <cstdint>
#include <vector>

namespace face
{
struct FaceFile;
struct SmokeStyle;

// Smoke on its own, at half the size: for robots whose picture is finished and whose smoke moves (robots/smoke_loop.h).
struct SmokePuff
{
	int x = 0;  // its place in a picture of half the size
	int y = 0;
	int width = 0;
	int height = 0;
	std::vector<uint8_t> points;  // rows of two numbers for each point: brightness and cover, from 0 to 255
};

class SmokeDrawing
{
public:
	// Which kind of smoke that face has.
	void Use(const FaceFile& face);

	// Draws the smoke of this pose; nothing if it has none.
	void Draw(const Pose& pose);

	// It as a cut-out drawing. Valid until the next call of Draw.
	const Sprite& Drawing() const { return sprite_; }

	// The same at half the size. grain: that of the paper, for the whole picture.
	void GetPuff(const int16_t* grain, SmokePuff& puff) const;

private:
	const SmokeStyle* style_ = nullptr;
	Sprite sprite_;
	std::vector<uint16_t> points_;
};
}

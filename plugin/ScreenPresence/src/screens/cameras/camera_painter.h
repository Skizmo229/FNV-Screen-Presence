// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Draws what one of the small screens shows at one moment, as an old television would: a part of what the camera sees,
// with grain, flicker, lines and dark edges; torn and rolling while the picture settles; or only snow. camera_wall.h
// says what there is to be seen, camera_worker.h calls this on its thread.
#pragma once

#include "camera_file.h"
#include "screen_places.h"

#include <array>
#include <cstdint>
#include <random>
#include <vector>

// So much of what a camera sees is on its screen at once, in width and in height.
constexpr double kPartOfViewSeen = 0.78;

// What a screen shows at one moment.
struct CameraShot
{
	int view = 0;            // of which camera (CameraFile::View)
	bool isSnow = false;     // no picture, only snow
	double left = 0;         // where the part begins that is seen, as a share of the whole view
	double top = 0;
	double unsettled = 0;    // how badly the picture rolls and tears: 1 = right after a change, 0 = not at all
	double noise = 1;        // how strong grain and flicker are; 1 = as usual, 0 = none
	double seconds = 0;      // a running time, for what goes on by itself
	double seed = 0;         // another number for each screen, so that they don't do the same at the same time
};

// The picture of one screen, and how it glows on the glass around it: blue, green, red and an unused byte for each
// point, first the full size and then the smaller copies.
struct PaintedScreen
{
	int part = 0;  // which one of kScreenPlaces
	std::vector<uint32_t> points;
	std::vector<uint32_t> glow;
};

class CameraPainter
{
public:
	// file: has to stay as long as this object.
	explicit CameraPainter(const CameraFile& file);

	// The picture for a screen.
	PaintedScreen Draw(int screen, const CameraShot& shot) const;

	// The picture of kDarkScreen.
	PaintedScreen DrawDarkGlass() const;

private:
	struct Plan;
	struct Row;

	Plan PlanOf(const CameraShot& shot, int size, std::mt19937& random) const;
	void DrawViewRow(const Plan& plan, const Row& row) const;
	void DrawSnowRow(const Plan& plan, const Row& row, uint32_t& tone, std::mt19937& random) const;
	const int* LightAcross(int size) const;

	const CameraFile& file_;
	std::vector<int8_t> grain_;  // rows of kGrainWidth points, of which each picture takes others
	std::array<int, kSmallScreenSize> lightAcrossSmall_;  // how light each column of a screen is; 256 = fully
	std::array<int, kLargeScreenSize> lightAcrossLarge_;
};

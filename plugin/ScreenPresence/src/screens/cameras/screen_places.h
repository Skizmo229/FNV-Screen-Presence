// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Where the small screens beside Mr. House have their pictures. All of them share one texture: each screen of the
// console's model shows a part of it, so ours keeps the parts where the game has them. Measured in the game's picture,
// nvpenthousemetalconsolescreen01.dds.
#pragma once

// A square part of the texture.
struct ScreenPlace
{
	int x;
	int y;
	int size;
};

// The texture is twice as fine as the game's. Smaller copies of it, each half as large, are for looking from further
// away.
constexpr int kCameraTextureSize = 1024;
constexpr int kCameraTextureLevels = 3;

constexpr int kLargeScreenSize = 512;
constexpr int kSmallScreenSize = 256;

// The screens that show a camera, and after them the glass of a screen that is off. The console's model has that one
// behind Mr. House, too.
constexpr int kCameraScreens = 6;
constexpr int kDarkScreen = 6;
constexpr ScreenPlace kScreenPlaces[] = {
	{0, 0, kLargeScreenSize},  // no screen that can be seen shows it
	{512, 0, kLargeScreenSize},
	{512, 512, kLargeScreenSize},
	{256, 512, kSmallScreenSize},  // nor this one
	{0, 768, kSmallScreenSize},
	{256, 768, kSmallScreenSize},
	{0, 512, kSmallScreenSize},
};
constexpr int kScreenParts = sizeof(kScreenPlaces) / sizeof(kScreenPlaces[0]);

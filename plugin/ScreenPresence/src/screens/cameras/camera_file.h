// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Reads ScreenPresence_Cameras.dat: what the security cameras beside Mr. House see, taken from the game's own picture
// of them. tools/screenpresence/packaging/cameras.py makes the file and says what is in it. Every colour in it is a
// byte for blue, one for green and one for red.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// What one camera sees: a square picture, equally light all over.
struct CameraView
{
	int size = 0;  // its width and its height
	const uint8_t* pixels = nullptr;
};

class CameraFile
{
public:
	// The first ones are twice as fine as the others, for the large screens.
	static constexpr int kViews = 6;
	static constexpr int kLargeViewSize = 512;
	static constexpr int kSmallViewSize = 256;

	static constexpr int kDarkGlassSize = 256;
	static constexpr int kTones = 256;

	// False if the file can't be read or isn't as expected. Everything below is only there after a true.
	bool Read(const std::wstring& path);

	const CameraView& View(int which) const { return views_[which]; }

	// The glass of a screen that is off, and what it looks like in the glow: kDarkGlassSize x kDarkGlassSize points.
	const uint8_t* DarkGlass() const { return darkGlass_; }
	const uint8_t* DarkGlassGlow() const { return darkGlassGlow_; }

	// How light the glow of a picture is: a colour for each of the kTones tones that a colour of the picture can have.
	const uint8_t* GlowOfTones() const { return glowOfTones_; }

private:
	bool ReadBytes(const std::wstring& path);
	const uint8_t* Take(size_t count);

	std::vector<uint8_t> bytes_;  // the whole file; the pointers point into it
	size_t position_ = 0;         // so far it has been taken apart
	std::array<CameraView, kViews> views_;
	const uint8_t* darkGlass_ = nullptr;
	const uint8_t* darkGlassGlow_ = nullptr;
	const uint8_t* glowOfTones_ = nullptr;
};

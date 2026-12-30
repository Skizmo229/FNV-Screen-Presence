// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The broken glass of a robot's screen: cracks that run out from where it was hit, and the picture behind them, which
// each piece of the glass shows a little displaced. The cracks belong to the glass, so they stay where they are while
// the picture moves, rolls or goes off. Who has which cracks is decided in robots/cracked_screens.h; nothing here knows
// the game.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

namespace crt_glass
{
	// How broken a glass is. Each stage has all the cracks of the one before it, and more.
	enum CrackStage
	{
		kWholeGlass,
		kFirstCracks,
		kManyCracks,
		kShattered,  // some pieces are missing
		kCrackStages,
	};

	// So many ways there are for a glass to break: where it was hit, and how the cracks run from there.
	constexpr int kCrackPatterns = 8;

	struct CrackLook
	{
		int stage = kWholeGlass;
		int pattern = 0;  // 0 to kCrackPatterns - 1

		bool operator==(const CrackLook& other) const
		{
			return stage == other.stage && (pattern == other.pattern || stage == kWholeGlass);
		}
		bool operator!=(const CrackLook& other) const { return !(*this == other); }
	};

	// The cracks of one look, worked out for pictures of one size.
	class Cracks
	{
	public:
		// For square pictures of a robot's screen, so many points on each side: 1024, or that divided by 2 or 4.
		Cracks(int size, const CrackLook& look);

		int Size() const { return size_; }
		const CrackLook& LookOfThese() const { return look_; }

		// Draws them over a picture (BGRX). They shine in its colours, and only a little when it is dark. Any thread.
		void Draw(uint8_t* picture) const;

	private:
		// What the broken glass does to one point.
		struct Point
		{
			uint8_t light = 0;  // how much of the picture's light is left; kWholeLight = all of it
			uint8_t shine = 0;  // how much a crack shines there
			int8_t right = 0;   // from how far beside it comes what is seen there, in points
			int8_t down = 0;

			bool ChangesPicture() const;
		};

		// The part of a row in which something is changed.
		struct Span
		{
			int from = 0;
			int to = 0;
		};

		int size_;
		CrackLook look_;
		std::vector<Point> points_;
		std::vector<Span> spans_;  // one for each row

		static constexpr int kWholeLight = 200;
	};

	// The cracks for this size (1024, or that divided by 2 or 4) and look, shared by all who ask for them. Null for a
	// whole glass. If nobody has asked for them lately they have to be worked out, which takes some hundredths of a
	// second. Any thread but the game's.
	std::shared_ptr<const Cracks> SharedCracks(int size, const CrackLook& look);

	// The same for the game's thread, which can't wait: null also as long as they aren't ready. To be asked again.
	std::shared_ptr<const Cracks> CracksIfReady(int size, const CrackLook& look);

	// Nobody needs any at the moment: gives the memory back. Who still has some keeps them. Any thread.
	void ForgetCracks();
}

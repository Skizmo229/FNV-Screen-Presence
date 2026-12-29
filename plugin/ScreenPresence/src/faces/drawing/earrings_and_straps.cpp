// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See earrings_and_straps.h. For every point of the canvas in which such a part may be, the functions work out from
// which place of its drawing it comes. An earring is small, so each point is worked out anew; a strap and hair are
// larger, so one goes along their rows in even steps. They round differently: one can't take the place of the other
// without changing pictures.
#include "earrings_and_straps.h"

#include <algorithm>
#include <cmath>

namespace face
{
namespace
{
	constexpr int kEarringEdge = 4;  // so far above and below its drawing an earring may get

	// A place within a cut-out drawing, counted in 1/65536 of a point from its upper left corner.
	struct FinePlace
	{
		int u;
		int v;
	};

	// Where the point that is so far from the hook comes from, in a drawing that has been turned around that.
	FinePlace PlaceInSprite(const Sprite& sprite, Point hook, Point fromHook, double cosine, double sine)
	{
		return {static_cast<int>(floor((hook.x + fromHook.x * cosine + fromHook.y * sine - sprite.x) * kFractionOne)),
		        static_cast<int>(floor((hook.y - fromHook.x * sine + fromHook.y * cosine - sprite.y) * kFractionOne))};
	}

	// The upper left one of the four points around a place in the drawing; null if that is outside.
	const uint16_t* PointsAround(const Sprite& sprite, FinePlace place)
	{
		const int column = place.u >> kFractionBits;
		const int row = place.v >> kFractionBits;
		if (static_cast<unsigned>(column) >= static_cast<unsigned>(sprite.width - 1) ||
		    static_cast<unsigned>(row) >= static_cast<unsigned>(sprite.height - 1))
			return nullptr;
		return sprite.points + static_cast<size_t>(row) * sprite.Stride() + column * kNumbersPerPoint;
	}

	struct Bounds
	{
		double left = 1e9;
		double top = 1e9;
		double right = -1e9;
		double bottom = -1e9;
	};

	// Where the corners of the drawing get to, from its hook.
	Bounds BoundsOfTurned(const Sprite& sprite, Point hook, double degrees)
	{
		Bounds bounds;
		for (int corner = 0; corner < 4; ++corner)
		{
			const double x = sprite.x + (corner & 1 ? sprite.width : 0) - hook.x;
			const double y = sprite.y + (corner & 2 ? sprite.height : 0) - hook.y;
			const Point turned = Turned({x, y}, degrees);
			bounds.left = (std::min)(bounds.left, turned.x);
			bounds.right = (std::max)(bounds.right, turned.x);
			bounds.top = (std::min)(bounds.top, turned.y);
			bounds.bottom = (std::max)(bounds.bottom, turned.y);
		}
		return bounds;
	}

	// Lays a drawing over the canvas, turned around a point of it that is to be at `hook`.
	void LayTurned(Canvas& canvas, const Sprite& sprite, Point hookInSprite, Point hook, double degrees)
	{
		const PointMixer& mixer = PointMixer::Shared();
		const double cosine = cos(degrees * kPi / 180);
		const double sine = sin(degrees * kPi / 180);
		const Bounds bounds = BoundsOfTurned(sprite, hookInSprite, degrees);
		const int left = (std::max)(canvas.X(), static_cast<int>(floor(hook.x + bounds.left)) - 1);
		const int right = (std::min)(canvas.X() + canvas.Width(), static_cast<int>(ceil(hook.x + bounds.right)) + 2);
		const int top = (std::max)(canvas.Y(), static_cast<int>(floor(hook.y + bounds.top)) - 1);
		const int bottom = (std::min)(canvas.Y() + canvas.Height(), static_cast<int>(ceil(hook.y + bounds.bottom)) + 2);
		const int stepU = static_cast<int>(floor(cosine * kFractionOne));
		const int stepV = static_cast<int>(floor(-sine * kFractionOne));
		for (int y = top; y < bottom; ++y)
		{
			const Point fromHook = {left - hook.x, y - hook.y};
			FinePlace place = PlaceInSprite(sprite, hookInSprite, fromHook, cosine, sine);
			uint16_t* point = canvas.PointAt(left, y);
			for (int x = left; x < right; ++x, place.u += stepU, place.v += stepV, point += kNumbersPerPoint)
			{
				const uint16_t* around = PointsAround(sprite, place);
				if (!around)
					continue;
				const uint32_t mixed = mixer.Mix(around, sprite.Stride(), place.u, place.v);
				if (mixed)
					LayOverPoint(point, mixed);
			}
		}
	}
}

void LayEarring(Canvas& canvas, const Earring& earring, double degrees)
{
	const Sprite& sprite = earring.sprite;
	const PointMixer& mixer = PointMixer::Shared();
	const double cosine = cos(degrees * kPi / 180);
	const double sine = sin(degrees * kPi / 180);
	for (int y = sprite.y - kEarringEdge; y < sprite.y + sprite.height + kEarringEdge; ++y)
		for (int x = sprite.x - kEarringReach; x < sprite.x + sprite.width + kEarringReach; ++x)
		{
			const Point fromHook = {x - earring.hook.x, y - earring.hook.y};
			const FinePlace place = PlaceInSprite(sprite, earring.hook, fromHook, cosine, sine);
			if (const uint16_t* around = PointsAround(sprite, place))
				LayOverPoint(canvas.PointAt(x, y), mixer.Mix(around, sprite.Stride(), place.u, place.v));
		}
}

void LayHair(Canvas& canvas, const SwingingHair& hair, double degrees)
{
	constexpr double kLeastDegrees = 0.01;
	if (fabs(degrees) < kLeastDegrees)
		LayOver(canvas, hair.sprite);  // as sharp as it was drawn
	else
		LayTurned(canvas, hair.sprite, hair.hook, hair.hook, degrees);
}

void LayStrap(Canvas& canvas, const ChinStrap& strap, double degrees, int helmetTurn, int helmetUp)
{
	const Point hook = {strap.hookOnHelmet[helmetTurn].x, strap.hookOnHelmet[helmetTurn].y - helmetUp};
	LayTurned(canvas, strap.sprite, strap.hook, hook, degrees);
}
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The glass over the face of a robot. See glass_tests.h.
#include "glass_tests.h"

#include "faces/drawing/face_drawing.h"
#include "glass/glass_shape.h"
#include "shared/checks.h"
#include "shared/film.h"
#include "shared/picture.h"
#include "shared/stopwatch.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
	using crt_glass::kRobotScreen;

	constexpr int kSize = face::kPictureSize;

	// Where the glass lies on the picture.
	const crt_glass::Shape& kGlass = crt_glass::ShapeOf(kRobotScreen);
	const int kMiddleX = static_cast<int>(kGlass.middleX * kSize);
	const int kMiddleY = static_cast<int>(kGlass.middleY * kSize);

	RECT SquareAround(int x, int y, int reach)
	{
		return {x - reach, y - reach, x + reach, y + reach};
	}

	// The face of a robot that holds still.
	class StillFace
	{
	public:
		explicit StillFace(const std::wstring& file)
		{
			if (!drawing_.Load(file))
				throw std::runtime_error("the file of the face can be read");
			pose.expression = drawing_.Face().manners->calm;
			drawing_.HoldStill(pose, 1);
		}

		face::Pose pose;

		// What the plugin puts on the screen, with the smaller copies.
		const std::vector<uint8_t>& DrawAll(int glassPercent) { return DrawAll(crt_glass::Look{glassPercent}); }
		const std::vector<uint8_t>& DrawAll(const crt_glass::Look& look)
		{
			crt_glass::SetLook(kRobotScreen, look);
			drawing_.Draw(pose, points_);
			return points_;
		}

		// The same without the copies.
		Picture Draw(int glassPercent) { return LargestOf(DrawAll(glassPercent)); }
		Picture Draw(const crt_glass::Look& look) { return LargestOf(DrawAll(look)); }

		// As the player sees it from there, in two steps: this is how the robot next to the player is drawn.
		const std::vector<uint8_t>& DrawAllFrom(const crt_glass::View& view)
		{
			std::vector<uint8_t> behindGlass;
			crt_glass::SetLook(kRobotScreen, {kUsualStrength});
			drawing_.DrawBehindGlass(pose, behindGlass);
			face::FaceDrawing::PutGlassInFront(behindGlass, view, points_);
			return points_;
		}

		Picture DrawFrom(const crt_glass::View& view) { return LargestOf(DrawAllFrom(view)); }

	private:
		static Picture LargestOf(const std::vector<uint8_t>& points)
		{
			Picture picture(kSize, kSize);
			std::copy_n(points.begin(), picture.points.size(), picture.points.begin());
			return picture;
		}

		face::FaceDrawing drawing_;
		std::vector<uint8_t> points_;
	};

	void TheGlassCanBeSwitchedOff(StillFace& still)
	{
		constexpr int kDrawings = 10;
		const auto milliseconds = [&](int glassPercent, int drawings) {
			const Stopwatch stopwatch;
			for (int i = 0; i < drawings; ++i)
				still.DrawAll(glassPercent);
			return stopwatch.Milliseconds() / drawings;
		};
		const std::vector<uint8_t> before = still.DrawAll(0);
		const double first = milliseconds(kUsualStrength, 1);  // the lens is made for it
		const double with = milliseconds(kUsualStrength, kDrawings);
		const double without = milliseconds(0, kDrawings);
		Tell("a drawing: %.1f ms without the glass, %.1f with it; the first one %.0f", without, with, first);
		Check(still.DrawAll(0) == before, "CrtGlass=0: exactly the picture there was before");
	}

	// How much of the light is left behind the glass, on a ring around the middle. ring: its size as a part of the
	// glass, whose edge is at 1.
	double LightLeft(const Picture& flat, const Picture& bent, double ring)
	{
		constexpr double kDegree = 0.0174533;
		double with = 0;
		double without = 0;
		for (int degrees = 0; degrees < 360; ++degrees)
		{
			const double right = std::cos(degrees * kDegree);
			const double down = std::sin(degrees * kDegree);
			const double sum =
				std::pow(std::fabs(right), kGlass.roundness) + std::pow(std::fabs(down), kGlass.roundness);
			const double toEdge = std::pow(sum, -1 / static_cast<double>(kGlass.roundness));
			const double x = (kGlass.middleX + right * toEdge * ring * kGlass.halfWidth) * kSize;
			const double y = (kGlass.middleY + down * toEdge * ring * kGlass.halfHeight) * kSize;
			const int column = static_cast<int>(x);
			const int row = static_cast<int>(std::clamp(y, 0.0, kSize - 1.0));
			with += bent.At(column, row)[kGreen];
			without += flat.At(column, row)[kGreen];
		}
		return with / without;
	}

	void TheMiddleStaysAndTheEdgeGetsDark(StillFace& still)
	{
		const Picture flat = still.Draw(0);
		const Picture bent = still.Draw(kUsualStrength);
		SavePicture("flat.png", flat);
		SavePicture("bent.png", bent);
		const double middle = Difference(flat, bent, kGreen, SquareAround(kMiddleX, kMiddleY, 60));
		const double halfWayOut = LightLeft(flat, bent, 0.45);
		const double nearEdge = LightLeft(flat, bent, 0.88);
		const double beyond = LightLeft(flat, bent, 1.02);
		Tell("the middle changes by %.2f of 255; light left half way out %.0f %%, near the edge %.0f %%, beyond it"
		     " %.0f %%",
		     middle, halfWayOut * 100, nearEdge * 100, beyond * 100);
		Check(middle < 2.5 && halfWayOut > 0.85 && nearEdge < 0.75 && beyond < 0.12,
		      "his face stays where it is and as large as it is; the edge gets dark, and there's a black border");
	}

	// How bright the rim of the glass is above the middle, in one colour.
	int RimAbove(const Picture& picture, Channel channel)
	{
		constexpr int kRimRows = 40;
		const int top = static_cast<int>((kGlass.middleY - kGlass.halfHeight) * kSize);
		int brightest = 0;
		for (int row = top; row < top + kRimRows; ++row)
			brightest = std::max<int>(brightest, picture.At(kMiddleX, row)[channel]);
		return brightest;
	}

	void TheLightOnTheRim(StillFace& still)
	{
		const Picture grey = still.Draw(kUsualStrength);
		still.pose.picture.red = true;
		const Picture red = still.Draw(kUsualStrength);
		still.pose.picture.red = false;
		SavePicture("red.png", red);
		Tell("the rim above: grey %d %d %d, in an alert %d %d %d", RimAbove(grey, kRed), RimAbove(grey, kGreen),
		     RimAbove(grey, kBlue), RimAbove(red, kRed), RimAbove(red, kGreen), RimAbove(red, kBlue));
		Check(RimAbove(red, kRed) > 2 * RimAbove(red, kGreen) &&
		          std::abs(RimAbove(grey, kRed) - RimAbove(grey, kGreen)) < 25,
		      "the light on the rim has the colour of the picture");
	}

	void AScreenThatIsOff(StillFace& still)
	{
		still.pose.picture.offStep = face::kOffSteps - 1;
		const Picture off = still.Draw(kUsualStrength);
		still.pose.picture.offStep = -1;
		SavePicture("off.png", off);
		// the unused byte of each point is 255
		const bool isEmpty = std::none_of(off.points.begin(), off.points.end(),
		                                  [](uint8_t value) { return value != 0 && value != 255; });
		Check(!isEmpty && RimAbove(off, kGreen) < 30, "the screen is off: the rim is dark too");
	}

	void SeenFromTheFront(StillFace& still)
	{
		// with the smaller copies
		const std::vector<uint8_t> usual = still.DrawAll(kUsualStrength);
		Check(still.DrawAllFrom({}) == usual, "from the front it's the fixed look that all the other robots have");
	}

	// How bright the picture is near its four edges.
	struct EdgeLight
	{
		double right;
		double left;
		double top;
		double bottom;
	};

	EdgeLight LightAtTheEdges(const Picture& picture)
	{
		constexpr double kWay = 0.8;  // from the middle to the edge
		const auto patch = [&](double right, double down) {
			const int x = static_cast<int>((kGlass.middleX + right * kGlass.halfWidth) * kSize);
			const int y = static_cast<int>((kGlass.middleY + down * kGlass.halfHeight) * kSize);
			return MeanBrightness(picture, kGreen, SquareAround(x, y, 20));
		};
		return {patch(kWay, 0), patch(-kWay, 0), patch(0, -kWay), patch(0, kWay)};
	}

	// How far a picture has moved against another: where the middle of the face fits best. In points, to the right or
	// down.
	int ShiftOf(const Picture& picture, const Picture& front, bool down)
	{
		constexpr int kFarthest = 45;
		constexpr int kStep = 3;  // it is enough to look at some of the points
		long long leastDifference = LLONG_MAX;
		int best = 0;
		for (int shift = -kFarthest; shift <= kFarthest; ++shift)
		{
			const int shiftX = down ? 0 : shift;
			const int shiftY = down ? shift : 0;
			long long difference = 0;
			for (int y = 400; y < 600; y += kStep)
				for (int x = 400; x < 640; x += kStep)
					difference += std::abs(picture.At(x + shiftX, y + shiftY)[kGreen] - front.At(x, y)[kGreen]);
			if (difference < leastDifference)
			{
				leastDifference = difference;
				best = shift;
			}
		}
		return best;
	}

	void SeenFromTheSides(StillFace& still)
	{
		const Picture front = still.DrawFrom({});
		const Picture right = still.DrawFrom({1, 0});
		const Picture left = still.DrawFrom({-1, 0});
		const Picture above = still.DrawFrom({0, 0.7f});
		const Picture below = still.DrawFrom({0, -0.7f});
		SavePicture("front.png", front);
		SavePicture("right.png", right);
		SavePicture("left.png", left);
		SavePicture("above.png", above);
		SavePicture("below.png", below);

		const EdgeLight atFront = LightAtTheEdges(front);
		const EdgeLight atRight = LightAtTheEdges(right);
		const EdgeLight atLeft = LightAtTheEdges(left);
		const EdgeLight atAbove = LightAtTheEdges(above);
		const EdgeLight atBelow = LightAtTheEdges(below);
		Tell("right and left edge: %.0f %.0f from the front, %.0f %.0f from the right, %.0f %.0f from the left",
		     atFront.right, atFront.left, atRight.right, atRight.left, atLeft.right, atLeft.left);
		Tell("top and bottom: %.0f %.0f from the front, %.0f %.0f from above, %.0f %.0f from below", atFront.top,
		     atFront.bottom, atAbove.top, atAbove.bottom, atBelow.top, atBelow.bottom);
		Check(atRight.left < 0.85 * atFront.left && atLeft.right < 0.85 * atFront.right &&
		          atRight.right > atRight.left && atLeft.left > atLeft.right,
		      "from the side: the far edge is darker");

		const int fromRight = ShiftOf(right, front, false);
		const int fromLeft = ShiftOf(left, front, false);
		const int fromAbove = ShiftOf(above, front, true);
		const int fromBelow = ShiftOf(below, front, true);
		Tell("the picture moves by %d and %d points to the right, %d and %d down", fromRight, fromLeft, fromAbove,
		     fromBelow);
		Check(fromRight > 15 && fromRight < 40 && fromLeft < -15 && fromAbove < -5 && fromBelow > 5,
		      "and the picture shifts behind the glass, towards the one who looks");
	}
}

// For people to look at.
static void SaveScanLines(StillFace& still)
{
	for (const int percent : {50, 100, 200})
		SavePicture("lines_" + std::to_string(percent) + ".png",
		            still.Draw({kUsualStrength, percent}));
}

void TestRobotScreen(const std::wstring& faceFile)
{
	StillFace still(faceFile);
	TheGlassCanBeSwitchedOff(still);
	TheMiddleStaysAndTheEdgeGetsDark(still);
	TheLightOnTheRim(still);
	AScreenThatIsOff(still);
	SeenFromTheFront(still);
	SeenFromTheSides(still);
	SaveScanLines(still);
	crt_glass::SetLook(kRobotScreen, {});
}

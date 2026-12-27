// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The glass over pictures that are made up, and how the view follows the player. See glass_tests.h.
#include "glass_tests.h"

#include "faces/face_limits.h"
#include "glass/behind_glass.h"
#include "glass/glass_shape.h"
#include "glass/lens.h"
#include "glass/picture_view.h"
#include "glass/view_follower.h"
#include "shared/checks.h"
#include "shared/picture.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace
{
	// By how much the light changes at most from one point to the next, on the way from the middle to the right or
	// down, up to 80 % of the way to the edge.
	int BiggestStep(const Picture& picture, const crt_glass::Shape& shape)
	{
		constexpr double kWay = 0.8;
		const int x = static_cast<int>(shape.middleX * picture.width);
		const int y = static_cast<int>(shape.middleY * picture.height);
		const int across = static_cast<int>(shape.halfWidth * picture.width * kWay);
		const int down = static_cast<int>(shape.halfHeight * picture.height * kWay);
		int biggest = 0;
		for (int i = 1; i < across; ++i)
			biggest = std::max(biggest, std::abs(picture.At(x + i, y)[kGreen] - picture.At(x + i - 1, y)[kGreen]));
		for (int i = 1; i < down; ++i)
			biggest = std::max(biggest, std::abs(picture.At(x, y + i)[kGreen] - picture.At(x, y + i - 1)[kGreen]));
		return biggest;
	}

	// On a picture that is equally bright everywhere, only the glass can be seen.
	void AnEvenlyBrightPicture(crt_glass::Kind kind, const char* name, int width, int height)
	{
		constexpr uint8_t kBrightness = 200;
		Picture even(width, height);
		std::fill(even.points.begin(), even.points.end(), kBrightness);
		Picture seen(width, height);
		crt_glass::Lens(width, height, kind, kUsualStrength).Draw(even.points.data(), seen.points.data());
		const int step = BiggestStep(seen, crt_glass::ShapeOf(kind));
		Tell("%s: from one point to the next the light changes by %d of 200 at most", name, step);
		Check(step <= 3, "the light falls off softly, without an outline");

		// A picture that rolls does it behind the glass: on this one nothing at all may be seen of it.
		crt_glass::View view;
		view.roll = {0, 0.4f, 1.4f, 0.7f};
		Picture rolling(width, height);
		crt_glass::SetStrengthPercent(kind, kUsualStrength);
		crt_glass::PutBehindGlass(even.points, rolling.points.data(), width, height, kind, view);
		crt_glass::SetStrengthPercent(kind, 0);
		Check(view.roll.ChangesPicture() && rolling == seen,
		      "while the picture rolls the glass stays where it is: its edge, its shade and its light");
	}

	// A picture in which no two points are the same.
	Picture NumberedPicture(int size)
	{
		Picture picture(size, size);
		for (uint32_t i = 0; i < static_cast<uint32_t>(size) * size; ++i)
			memcpy(&picture.points[i * kPointBytes], &i, kPointBytes);
		return picture;
	}

	void ARollingPicture()
	{
		constexpr double kMostMs = 6;
		constexpr int kSize = face::kPictureSize;
		constexpr size_t kQuarter = static_cast<size_t>(kSize) * kSize / 4 * kPointBytes;
		const Picture picture = NumberedPicture(kSize);
		Picture rolled(kSize, kSize);
		crt_glass::Roll roll;
		const auto draw = [&] {
			crt_glass::RollPicture(picture.points.data(), rolled.points.data(), kSize, kSize, roll);
		};

		roll.runDown = 3;
		const bool changesNothing = !roll.ChangesPicture();
		draw();
		const bool isWhereItBegan = rolled == picture;

		// a quarter further: the upper quarter of the picture is seen again at the lower end
		roll.runDown = 0.25f;
		draw();
		const bool isAQuarterFurther = !memcmp(&rolled.points[0], &picture.points[kQuarter], 3 * kQuarter) &&
		                               !memcmp(&rolled.points[3 * kQuarter], &picture.points[0], kQuarter);

		roll.visibleWidth = 1.4f;
		roll.visibleHeight = 0.7f;
		const double milliseconds = BestMilliseconds(kMostMs, draw);
		Tell("rolling a picture takes %.1f ms", milliseconds);
		Check(changesNothing && isWhereItBegan && isAQuarterFurther && milliseconds < kMostMs,
		      "it runs through and begins anew at its edge; a whole number of times is where it began");
	}

	// The player appears at 45 degrees to the right and stays there. Every step of the view means one more drawing.
	void ThePlayerWalksAround()
	{
		constexpr double kFrameSeconds = 1 / 60.0;
		constexpr int kFramesOfWalk = 180;
		constexpr int kFramesOfRest = 300;
		const crt_glass::View target = {1, 0};
		crt_glass::ViewFollower follower;
		double now = 100;
		int drawings = 0;
		float biggestStep = 0;
		for (int frame = 0; frame < kFramesOfWalk; ++frame)
		{
			const float before = follower.Current().fromRight;
			drawings += follower.Follow(target, now);
			biggestStep = std::max(biggestStep, follower.Current().fromRight - before);
			now += kFrameSeconds;
		}
		int drawingsLater = 0;
		for (int frame = 0; frame < kFramesOfRest; ++frame)
		{
			drawingsLater += follower.Follow(target, now);
			now += kFrameSeconds;
		}
		Tell("the player appears at 45 degrees: %d pictures, at most %.2f at once, then %d more in 5 s", drawings,
		     biggestStep, drawingsLater);
		const bool isThere = std::fabs(follower.Current().fromRight - target.fromRight) < 0.02f;
		Check(drawings > 8 && biggestStep < 0.4f && isThere && !drawingsLater,
		      "it follows him calmly, and when he stands still nothing is drawn");
	}
}

void TestPlainPictures()
{
	AnEvenlyBrightPicture(crt_glass::kRobotScreen, "a robot's screen", face::kPictureSize, face::kPictureSize);
	AnEvenlyBrightPicture(crt_glass::kBigScreen, "a big screen", 1728, 1080);
	ARollingPicture();
	ThePlayerWalksAround();
}

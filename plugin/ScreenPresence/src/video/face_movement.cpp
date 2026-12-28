// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See face_movement.h. The method is that of Lucas and Kanade, on a pyramid: first on tiny copies of the pictures,
// where even a big movement is only a pixel or two, then on larger and larger ones, each of which refines what the one
// before has found. It looks at both pictures from half way between them: where a point has moved by m, the first
// picture m/2 before it and the second one m/2 behind it look the same.
#include "face_movement.h"

#include <cstdint>
#include <functional>
#include <numeric>
#include <utility>

namespace
{
	constexpr int kSampleStep = 2;         // every second pixel of a cell is enough, in both directions
	constexpr int kSmallestHeight = 32;    // copies that are lower than that aren't made smaller any more
	constexpr int kRounds = 4;             // so often each level is refined
	constexpr float kLongestStep = 1;      // and by no more than this at once, in its own pixels
	constexpr int kWindow = 2;             // how far around a point the pictures are compared
	constexpr int kSmoothing = 1;          // so far a point takes its neighbours along
	constexpr float kStillness = 4;        // where there is nothing to see, nothing moves
	constexpr int kLips = 6;               // cells: what is smaller than about twice that isn't the head

	using Pyramid = std::vector<NumberPlane>;  // the largest copy comes first

	// The movement while it is worked out, in pixels of the level.
	struct Flow
	{
		NumberPlane right;
		NumberPlane down;
	};

	// The brightness of each cell of a picture. The green alone will do.
	NumberPlane Shrink(const PixelBuffer& pixels, int width, int height)
	{
		constexpr int kCell = FaceMovement::kCell;
		constexpr int kSamples = (kCell / kSampleStep) * (kCell / kSampleStep);
		NumberPlane small(width / kCell, height / kCell);
		for (int y = 0; y < small.Height(); ++y)
			for (int x = 0; x < small.Width(); ++x)
			{
				int sum = 0;
				for (int row = 0; row < kCell; row += kSampleStep)
				{
					const size_t first = static_cast<size_t>(y * kCell + row) * width + x * kCell;
					const uint8_t* const green = &pixels[first * kBytesPerPixel + 1];
					for (int column = 0; column < kCell; column += kSampleStep)
						sum += green[column * kBytesPerPixel];
				}
				small.At(x, y) = sum / static_cast<float>(kSamples);
			}
		return small;
	}

	NumberPlane Halve(const NumberPlane& plane)
	{
		NumberPlane half(plane.Width() / 2, plane.Height() / 2);
		for (int y = 0; y < half.Height(); ++y)
			for (int x = 0; x < half.Width(); ++x)
				half.At(x, y) = (plane.Near(2 * x, 2 * y) + plane.Near(2 * x + 1, 2 * y) +
				                 plane.Near(2 * x, 2 * y + 1) + plane.Near(2 * x + 1, 2 * y + 1)) / 4;
		return half;
	}

	Pyramid BuildPyramid(const PixelBuffer& pixels, int width, int height)
	{
		Pyramid levels;
		levels.push_back(Shrink(pixels, width, height));
		while (levels.back().Height() >= kSmallestHeight)
			levels.push_back(Halve(levels.back()));
		return levels;
	}

	// The mean over a square around each number, in rows and then in columns. A running sum makes it independent of the
	// size.
	void BlurOnce(NumberPlane& plane, NumberPlane& between, int radius)
	{
		const int size = 2 * radius + 1;
		for (int y = 0; y < plane.Height(); ++y)
		{
			float sum = 0;
			for (int i = -radius; i <= radius; ++i)
				sum += plane.Near(i, y);
			for (int x = 0; x < plane.Width(); ++x)
			{
				between.At(x, y) = sum / size;
				sum += plane.Near(x + radius + 1, y) - plane.Near(x - radius, y);
			}
		}
		for (int x = 0; x < plane.Width(); ++x)
		{
			float sum = 0;
			for (int i = -radius; i <= radius; ++i)
				sum += between.Near(x, i);
			for (int y = 0; y < plane.Height(); ++y)
			{
				plane.At(x, y) = sum / size;
				sum += between.Near(x, y + radius + 1) - between.Near(x, y - radius);
			}
		}
	}

	// Twice, which is close to a round blur.
	void Blur(NumberPlane& plane, int radius)
	{
		NumberPlane between(plane.Width(), plane.Height());
		BlurOnce(plane, between, radius);
		BlurOnce(plane, between, radius);
	}

	// The movement that was found on one level, for the next larger one.
	Flow Enlarge(const Flow& flow, int width, int height)
	{
		Flow large{NumberPlane(width, height), NumberPlane(width, height)};
		const float scaleX = static_cast<float>(width) / flow.right.Width();
		const float scaleY = static_cast<float>(height) / flow.right.Height();
		for (int y = 0; y < height; ++y)
			for (int x = 0; x < width; ++x)
			{
				const float fromX = (x + .5f) / scaleX - .5f;
				const float fromY = (y + .5f) / scaleY - .5f;
				large.right.At(x, y) = flow.right.Between(fromX, fromY) * scaleX;
				large.down.At(x, y) = flow.down.Between(fromX, fromY) * scaleY;
			}
		return large;
	}

	// Refines the movement on one level of the pyramids.
	class LevelRefiner
	{
	public:
		LevelRefiner(const NumberPlane& from, const NumberPlane& to, Flow& flow) :
			width_(from.Width()), height_(from.Height()), from_(from), to_(to), flow_(flow),
			bentFrom_(width_, height_), bentTo_(width_, height_), xx_(width_, height_), xy_(width_, height_),
			yy_(width_, height_), xt_(width_, height_), yt_(width_, height_)
		{
		}

		void Refine()
		{
			BendBoth();
			Compare();
			for (NumberPlane* products : {&xx_, &xy_, &yy_, &xt_, &yt_})
				Blur(*products, kWindow);
			Solve();
			Blur(flow_.right, kSmoothing);
			Blur(flow_.down, kSmoothing);
		}

	private:
		// Both pictures as they look half way, if the movement is right.
		void BendBoth()
		{
			for (int y = 0; y < height_; ++y)
				for (int x = 0; x < width_; ++x)
				{
					const float right = flow_.right.At(x, y) / 2;
					const float down = flow_.down.At(x, y) / 2;
					bentFrom_.At(x, y) = from_.Between(x - right, y - down);
					bentTo_.At(x, y) = to_.Between(x + right, y + down);
				}
		}

		// How the brightness changes from left to right (x), from top to bottom (y) and from one picture to the other
		// (t), each multiplied with each.
		void Compare()
		{
			for (int y = 0; y < height_; ++y)
				for (int x = 0; x < width_; ++x)
				{
					const float slopeX = (bentFrom_.Near(x + 1, y) - bentFrom_.Near(x - 1, y) + bentTo_.Near(x + 1, y) -
					                      bentTo_.Near(x - 1, y)) / 4;
					const float slopeY = (bentFrom_.Near(x, y + 1) - bentFrom_.Near(x, y - 1) + bentTo_.Near(x, y + 1) -
					                      bentTo_.Near(x, y - 1)) / 4;
					const float difference = bentTo_.At(x, y) - bentFrom_.At(x, y);
					xx_.At(x, y) = slopeX * slopeX;
					xy_.At(x, y) = slopeX * slopeY;
					yy_.At(x, y) = slopeY * slopeY;
					xt_.At(x, y) = slopeX * difference;
					yt_.At(x, y) = slopeY * difference;
				}
		}

		// The movement that explains the difference best: two equations with two unknowns for each point.
		void Solve()
		{
			for (int y = 0; y < height_; ++y)
				for (int x = 0; x < width_; ++x)
				{
					const float xx = xx_.At(x, y) + kStillness;
					const float xy = xy_.At(x, y);
					const float yy = yy_.At(x, y) + kStillness;
					const float xt = xt_.At(x, y);
					const float yt = yt_.At(x, y);
					const float determinant = xx * yy - xy * xy;
					flow_.right.At(x, y) -= Limited((yy * xt - xy * yt) / determinant);
					flow_.down.At(x, y) -= Limited((xx * yt - xy * xt) / determinant);
				}
		}

		static float Limited(float step) { return std::min(kLongestStep, std::max(-kLongestStep, step)); }

		int width_;
		int height_;
		const NumberPlane& from_;
		const NumberPlane& to_;
		Flow& flow_;
		NumberPlane bentFrom_;
		NumberPlane bentTo_;
		NumberPlane xx_;
		NumberPlane xy_;
		NumberPlane yy_;
		NumberPlane xt_;
		NumberPlane yt_;
	};

	void MeasureLength(FaceMovement& movement)
	{
		const std::vector<float>& right = movement.right.Values();
		const std::vector<float>& down = movement.down.Values();
		std::vector<float> lengths(right.size());
		for (size_t i = 0; i < lengths.size(); ++i)
			lengths[i] = sqrtf(right[i] * right[i] + down[i] * down[i]);
		const size_t tenth = std::max<size_t>(1, lengths.size() / 10);
		const auto end = lengths.begin() + tenth;
		std::nth_element(lengths.begin(), end, lengths.end(), std::greater<float>());
		movement.farthestPixels = *std::max_element(lengths.begin(), end);
		movement.meanPixels = std::accumulate(lengths.begin(), end, 0.f) / tenth;
	}
}

void KeepOnlyTheHead(FaceMovement& movement)
{
	Blur(movement.right, kLips);
	Blur(movement.down, kLips);
	MeasureLength(movement);
}

FaceMovement FindFaceMovement(const PixelBuffer& from, const PixelBuffer& to, int width, int height)
{
	const Pyramid fromLevels = BuildPyramid(from, width, height);
	const Pyramid toLevels = BuildPyramid(to, width, height);
	const NumberPlane& smallest = fromLevels.back();
	Flow flow{NumberPlane(smallest.Width(), smallest.Height()), NumberPlane(smallest.Width(), smallest.Height())};
	for (size_t level = fromLevels.size(); level-- > 0;)
	{
		const NumberPlane& size = fromLevels[level];
		if (flow.right.Width() != size.Width() || flow.right.Height() != size.Height())
			flow = Enlarge(flow, size.Width(), size.Height());
		LevelRefiner refiner(fromLevels[level], toLevels[level], flow);
		for (int round = 0; round < kRounds; ++round)
			refiner.Refine();
	}
	FaceMovement movement{std::move(flow.right), std::move(flow.down)};
	for (NumberPlane* direction : {&movement.right, &movement.down})
		for (float& distance : direction->Values())
			distance *= FaceMovement::kCell;
	MeasureLength(movement);
	return movement;
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See face_movement.h. The method is that of Lucas and Kanade, on a pyramid: first on tiny copies of the pictures,
// where even a big movement is only a pixel or two, then on larger and larger ones, each of which refines what the one
// before has found. It looks at both pictures from half way between them: where a point has moved by m, the first
// picture m/2 before it and the second one m/2 behind it look the same.
#include "face_movement.h"

#include "easing.h"

#include <array>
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

	// Where Mr. House's head is in his videos, as parts of the width or height: an ellipse.
	struct Ellipse
	{
		float middleX;
		float middleY;
		float halfWidth;
		float halfHeight;

		// How far a place is from the middle: 1 = on the edge.
		float AwayFromMiddle(float x, float y) const
		{
			const float across = (x - middleX) / halfWidth;
			const float along = (y - middleY) / halfHeight;
			return sqrtf(across * across + along * along);
		}
	};
	constexpr Ellipse kHead = {0.486f, 0.42f, 0.19f, 0.42f};
	constexpr Ellipse kFace = {0.486f, 0.42f, 0.15f, 0.42f};  // without his ears
	constexpr float kHeadEndsAt = 1.35f;  // the edge of his head is soft: from there on, nothing goes with it any more

	// The parts of it that move by themselves: his brows and eyes, and everything from his lips down.
	struct Box
	{
		float left;
		float top;
		float right;
		float bottom;
	};
	constexpr Box kBrowsAndEyes = {0.37f, 0.3f, 0.6f, 0.5f};
	constexpr float kLipsBegin = 0.6f;

	constexpr double kLeastDoubt = 1;     // grey values: smaller differences than this say nothing against a point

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

	// Both pictures as they look half way, if the movement is right.
	void BendBoth(const NumberPlane& from, const NumberPlane& to, const Flow& flow, NumberPlane& bentFrom,
	              NumberPlane& bentTo)
	{
		for (int y = 0; y < from.Height(); ++y)
			for (int x = 0; x < from.Width(); ++x)
			{
				const float right = flow.right.At(x, y) / 2;
				const float down = flow.down.At(x, y) / 2;
				bentFrom.At(x, y) = from.Between(x - right, y - down);
				bentTo.At(x, y) = to.Between(x + right, y + down);
			}
	}

	// How the brightness changes at a point: from left to right, from top to bottom, and from one picture to the other.
	struct Slopes
	{
		float x;
		float y;
		float difference;
	};

	Slopes SlopesAt(const NumberPlane& from, const NumberPlane& to, int x, int y)
	{
		return {(from.Near(x + 1, y) - from.Near(x - 1, y) + to.Near(x + 1, y) - to.Near(x - 1, y)) / 4,
		        (from.Near(x, y + 1) - from.Near(x, y - 1) + to.Near(x, y + 1) - to.Near(x, y - 1)) / 4,
		        to.At(x, y) - from.At(x, y)};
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
			BendBoth(from_, to_, flow_, bentFrom_, bentTo_);
			Compare();
			for (NumberPlane* products : {&xx_, &xy_, &yy_, &xt_, &yt_})
				Blur(*products, kWindow);
			Solve();
			Blur(flow_.right, kSmoothing);
			Blur(flow_.down, kSmoothing);
		}

	private:
		// The slopes from left to right (x), from top to bottom (y) and from one picture to the other (t), each multiplied
		// with each.
		void Compare()
		{
			for (int y = 0; y < height_; ++y)
				for (int x = 0; x < width_; ++x)
				{
					const Slopes slopes = SlopesAt(bentFrom_, bentTo_, x, y);
					xx_.At(x, y) = slopes.x * slopes.x;
					xy_.At(x, y) = slopes.x * slopes.y;
					yy_.At(x, y) = slopes.y * slopes.y;
					xt_.At(x, y) = slopes.x * slopes.difference;
					yt_.At(x, y) = slopes.y * slopes.difference;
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

	// Whether it can be seen there how his head moves: at his hair, ears and nose, and at the outline.
	bool ShowsTheHead(float x, float y)
	{
		const Box& box = kBrowsAndEyes;
		const bool movesByItself = y > kLipsBegin || (x > box.left && x < box.right && y > box.top && y < box.bottom);
		return !movesByItself && kHead.AwayFromMiddle(x, y) < kHeadEndsAt;
	}

	// How a head moves that isn't bent. It has six ways to do that, and each is a movement of the whole picture. That it
	// is round matters most: when he nods, his nose goes down, but his ears and the outline of his head hardly do.
	class HeadMovement
	{
	public:
		// Finds out what is still missing, on one level of the pyramids.
		void Refine(const NumberPlane& from, const NumberPlane& to)
		{
			NumberPlane bentFrom(from.Width(), from.Height());
			NumberPlane bentTo(from.Width(), from.Height());
			BendBoth(from, to, AsFlow(from.Width(), from.Height()), bentFrom, bentTo);

			std::vector<Witness> witnesses;
			for (int y = 0; y < from.Height(); ++y)
				for (int x = 0; x < from.Width(); ++x)
					if (ShowsTheHead((x + .5f) / from.Width(), (y + .5f) / from.Height()))
						witnesses.push_back(Ask(SlopesAt(bentFrom, bentTo, x, y), WaysAt(x, y, from.Width(), from.Height())));
			if (!witnesses.empty())
				Believe(witnesses, from.Height() < kFinestHeight);
		}

		// The movement of every point, in points of a picture of this size.
		Flow AsFlow(int width, int height) const
		{
			Flow flow{NumberPlane(width, height), NumberPlane(width, height)};
			for (int y = 0; y < height; ++y)
				for (int x = 0; x < width; ++x)
				{
					const Ways ways = WaysAt(x, y, width, height);
					for (int way = 0; way < kWays; ++way)
					{
						flow.right.At(x, y) += static_cast<float>(amounts_[way] * ways[way].right);
						flow.down.At(x, y) += static_cast<float>(amounts_[way] * ways[way].down);
					}
				}
			return flow;
		}

	private:
		static constexpr int kWays = 6;
		static constexpr int kFinestHeight = 100;  // only the largest copy is higher

		struct Step
		{
			double right;
			double down;
		};
		using Ways = std::array<Step, kWays>;
		using Amounts = std::array<double, kWays>;

		// What one point says: how much brighter it gets with each of the ways, and how much brighter it is.
		struct Witness
		{
			Amounts changes;
			double difference;
		};

		// Where a point goes with each of the ways, for an amount of 1: that is the height of the picture.
		static Ways WaysAt(int x, int y, int width, int height)
		{
			const float placeX = (x + .5f) / width;
			const float placeY = (y + .5f) / height;
			const double right = (placeX - kHead.middleX) * width;
			const double down = (placeY - kHead.middleY) * height;
			const double part = Ease((kHeadEndsAt - kHead.AwayFromMiddle(placeX, placeY)) / (kHeadEndsAt - 1));
			const double fromMiddle = kFace.AwayFromMiddle(placeX, placeY);
			const double depth = height * sqrt(std::max(0.0, 1 - fromMiddle * fromMiddle));
			return {{
				{part * height, 0},             // he moves to the side,
				{0, part * height},             // up or down,
				{part * right, part * down},    // or closer;
				{-part * down, part * right},   // he tilts his head,
				{depth, 0},                     // turns it,
				{0, depth},                     // or nods
			}};
		}

		static Witness Ask(const Slopes& slopes, const Ways& ways)
		{
			Witness witness = {{}, slopes.difference};
			for (int way = 0; way < kWays; ++way)
				witness.changes[way] = slopes.x * ways[way].right + slopes.y * ways[way].down;
			return witness;
		}

		// The movement that explains most of them best. Those that contradict it count little, unless all are to count the
		// same: something else moves there.
		void Believe(const std::vector<Witness>& witnesses, bool allCountTheSame)
		{
			std::vector<double> doubts;
			for (const Witness& witness : witnesses)
				doubts.push_back(std::fabs(witness.difference));
			const auto middle = doubts.begin() + doubts.size() / 2;
			std::nth_element(doubts.begin(), middle, doubts.end());
			const double usualDoubt = std::max(kLeastDoubt, 2 * *middle);

			std::array<Amounts, kWays> products = {};
			Amounts results = {};
			for (const Witness& witness : witnesses)
			{
				const double doubt = allCountTheSame ? 0 : witness.difference / usualDoubt;
				const double trust = 1 / ((1 + doubt * doubt) * (1 + doubt * doubt));
				for (int row = 0; row < kWays; ++row)
				{
					for (int column = 0; column < kWays; ++column)
						products[row][column] += trust * witness.changes[row] * witness.changes[column];
					results[row] -= trust * witness.changes[row] * witness.difference;
				}
			}
			const Amounts missing = Solve(products, results);
			for (int way = 0; way < kWays; ++way)
				amounts_[way] += missing[way];
		}

		// As many equations as unknowns, one after the other. If there is nothing to see, nothing moves.
		static Amounts Solve(std::array<Amounts, kWays> products, Amounts results)
		{
			for (int i = 0; i < kWays; ++i)
				products[i][i] = products[i][i] * 1.001 + 1;
			for (int row = 0; row < kWays; ++row)
				for (int below = row + 1; below < kWays; ++below)
				{
					const double factor = products[below][row] / products[row][row];
					for (int column = row; column < kWays; ++column)
						products[below][column] -= factor * products[row][column];
					results[below] -= factor * results[row];
				}
			for (int row = kWays - 1; row >= 0; --row)
			{
				for (int column = row + 1; column < kWays; ++column)
					results[row] -= products[row][column] * results[column];
				results[row] /= products[row][row];
			}
			return results;
		}

		Amounts amounts_ = {};
	};

	FaceMovement InPixels(Flow&& flow)
	{
		FaceMovement movement{std::move(flow.right), std::move(flow.down)};
		for (NumberPlane* direction : {&movement.right, &movement.down})
			for (float& distance : direction->Values())
				distance *= FaceMovement::kCell;
		return movement;
	}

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

FaceMovement FindHeadMovement(const PixelBuffer& from, const PixelBuffer& to, int width, int height)
{
	const Pyramid fromLevels = BuildPyramid(from, width, height);
	const Pyramid toLevels = BuildPyramid(to, width, height);
	HeadMovement head;
	for (size_t level = fromLevels.size() - 1; level-- > 0;)  // too little of a head is left on the smallest one
		for (int round = 0; round < kRounds; ++round)
			head.Refine(fromLevels[level], toLevels[level]);
	FaceMovement movement = InPixels(head.AsFlow(fromLevels[0].Width(), fromLevels[0].Height()));
	MeasureLength(movement);
	return movement;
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
	FaceMovement movement = InPixels(std::move(flow));
	MeasureLength(movement);
	return movement;
}

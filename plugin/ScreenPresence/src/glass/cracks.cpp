// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See cracks.h. A glass that is hit breaks in a star: long cracks run outwards, and short ones join them, like the
// threads of a spider's web. Every point of the picture is looked at from the middle of the star: between which two
// long cracks it lies, and between which rings. That says how far away the next crack is, and which piece of the glass
// it is on. The numbers that make the look were chosen by eye. All lengths are points of a picture kDrawnSize wide.
#include "cracks.h"

#include "../util/busy_mark.h"
#include "glass_shape.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <exception>
#include <mutex>
#include <thread>
#include <utility>

namespace crt_glass
{
	namespace
	{
		constexpr int kDrawnPoints = 1024;
		constexpr double kDrawnSize = kDrawnPoints;
		constexpr double kPi = 3.14159265358979;
		constexpr double kFullTurn = 2 * kPi;

		// ---- the star
		constexpr int kMostRays = 13;        // the long cracks
		constexpr int kFewestRays = 9;
		constexpr int kRings = 5;            // the short ones
		constexpr double kRingAt[kRings] = {24, 58, 112, 196, 318};
		constexpr double kRingUneven = 0.2;  // a ring is so much further in or out at each ray
		constexpr int kBends = 40;           // a ray changes its direction so often
		constexpr double kBendEvery = 27;
		constexpr double kBendMost = 7;
		constexpr double kRayUneven = 0.32;  // of the angle between two rays

		// ---- the cracks
		constexpr double kThickAtMiddle = 3.6;
		constexpr double kThickAtTip = 1.2;
		constexpr double kThinnerFrom = 170;     // so far out it has lost most of that difference
		constexpr double kRingThickness = 0.75;  // of a ray's at that place
		constexpr double kDarkness = 0.72;       // so much light a crack takes
		constexpr double kShineBeside = 1.8;     // the lit edge is so far beside the middle of the crack,
		constexpr double kShineWidth = 1.4;      // and so wide
		constexpr double kGlowWidth = 7;         // the glass around a crack scatters some light
		constexpr double kGlow = 0.07;
		constexpr double kTipLength = 110;       // a crack gets thin over that length

		// ---- the pieces
		constexpr double kPieceLight = 0.09;     // one can be so much lighter or darker than the others
		constexpr double kHoleLight = 0.10;      // what is seen where one is missing
		constexpr double kCrumbs = 15;           // around the middle there are only crumbs, so far out
		constexpr double kCrumbSize = 5;

		// Where the light comes from: above, a little from the left, as on the rim.
		constexpr double kLightAcross = -0.5;
		constexpr double kLightDown = -0.87;

		constexpr double kDarkShine = 24;        // how bright a crack is on a dark screen, 0 to 255
		constexpr double kShineOfPicture = 1.7;  // and how much brighter than the picture around it
		constexpr int kColourEvery = 16;         // every so many points are looked at for that

		constexpr int kThreads = 4;
		constexpr size_t kMostKept = 8;          // more than are drawn live at once; each takes 4 bytes for a point

		// How far each stage has got.
		struct Progress
		{
			double rays;         // so many of the rays are there
			double shortest;     // how long they are
			double longest;
			double rings;        // so many of the pieces of a ring are there: near the middle, and less further out
			double displaced;    // so far a piece can be displaced
			int holes;           // so many pieces are missing
			bool hasSecondStar;
		};
		constexpr Progress kProgress[kCrackStages] = {
			{0, 0, 0, 0, 0, 0, false},
			{0.65, 150, 400, 0.5, 3, 0, false},
			{0.85, 280, 900, 0.75, 5, 0, false},
			{1, 520, 1300, 0.95, 8, 3, true},
		};

		// Numbers that look random, but are always the same for the same seed.
		class Numbers
		{
		public:
			explicit Numbers(uint32_t seed) : state_(seed * 0x9E3779B1u + 0x7F4A7C15u) {}

			// From 0 to 1.
			double Next()
			{
				state_ ^= state_ << 13;
				state_ ^= state_ >> 17;
				state_ ^= state_ << 5;
				return (state_ >> 8) / static_cast<double>(1 << 24);
			}

			// From -1 to 1.
			double EitherWay() { return Next() * 2 - 1; }

		private:
			uint32_t state_;
		};

		double Clamped(double value)
		{
			return std::clamp(value, 0.0, 1.0);
		}

		double Soft(double value)
		{
			const double part = Clamped(value);
			return part * part * (3 - 2 * part);
		}

		// What the broken glass does to one point, before it is rounded.
		struct Effect
		{
			double light = 1;
			double shine = 0;
			double right = 0;
			double down = 0;
		};

		// One star of cracks.
		class Star
		{
		public:
			Star(uint32_t seed, double middleX, double middleY, const Progress& progress);

			void AddTo(Effect& effect, double x, double y) const;

		private:
			struct Ray
			{
				double angle;
				double length;                      // 0: it isn't there yet
				std::array<double, kBends> aside;   // how far it is beside its straight line
				std::array<double, kBends> shines;  // and how much its edge does
			};

			// The glass between two rays and two rings.
			struct Piece
			{
				double light = 1;
				double right = 0;
				double down = 0;
				bool isMissing = false;
			};

			// Where a point is, seen from the middle.
			struct Place
			{
				double distance;
				int sector;      // it is between this ray and the next one
				int next;
				double part;     // how far from the one to the other, 0 to 1
				double width;    // the angle between them
				double reach;    // how far out both of them run
			};

			// What is the same for all points so far from the middle.
			struct Circle
			{
				std::array<double, kMostRays> angles;  // at which each ray crosses it, 0 to a full turn
				double thickness;                      // of a crack there
			};

			static double Along(const std::array<double, kBends>& values, double distance);
			Circle CircleAt(double distance) const;
			int SectorOf(double angle, const Circle& circle, double& part, double& width) const;
			double RingAt(int ring, int sector, double part, double width) const;
			void AddRings(Effect& effect, const Place& place, double thickness, double right, double down) const;
			void AddRays(Effect& effect, const Place& place, const Circle& circle) const;
			static void AddCrumbs(Effect& effect, double distance, double right, double down);
			static void AddCrack(Effect& effect, double beside, double thickness, double facesLight, double shines);

			double middleX_;
			double middleY_;
			int rayCount_;
			std::array<Ray, kMostRays> rays_ = {};
			std::array<std::array<double, kMostRays>, kRings> rings_ = {};    // how far out each is at each ray
			std::array<std::array<bool, kMostRays>, kRings> isJoined_ = {};   // whether it is there behind that ray
			std::array<std::array<Piece, kMostRays>, kRings + 1> pieces_ = {};
			std::vector<Circle> circles_;  // one for each point of distance
		};

		// Everything is drawn from the numbers in the same order for each stage, so that the cracks of one stage are
		// still there in the next.
		Star::Star(uint32_t seed, double middleX, double middleY, const Progress& progress) :
			middleX_(middleX), middleY_(middleY)
		{
			Numbers numbers(seed);
			rayCount_ = kFewestRays + static_cast<int>(numbers.Next() * (kMostRays - kFewestRays + 1));
			rayCount_ = (std::min)(rayCount_, kMostRays);
			const double turned = numbers.Next();
			for (int i = 0; i < rayCount_; ++i)
			{
				Ray& ray = rays_[i];
				ray.angle = (i + turned + kRayUneven * numbers.EitherWay()) * kFullTurn / rayCount_;
				const double comesAt = (i * 5 % rayCount_ + 0.5) / rayCount_;  // the first ones aren't side by side
				const double reach = numbers.Next();
				ray.length = comesAt < progress.rays ?
				                 progress.shortest + (progress.longest - progress.shortest) * reach * reach :
				                 0;
				double aside = 0;
				for (int bend = 0; bend < kBends; ++bend)
				{
					ray.aside[bend] = aside;
					aside += kBendMost * numbers.EitherWay();
					ray.shines[bend] = 0.25 + 0.75 * numbers.Next();
				}
			}
			for (int ring = 0; ring < kRings; ++ring)
				for (int i = 0; i < rayCount_; ++i)
				{
					rings_[ring][i] = kRingAt[ring] * (1 + kRingUneven * numbers.EitherWay());
					isJoined_[ring][i] = numbers.Next() < progress.rings * (1 - 0.13 * ring);
				}
			for (auto& ring : pieces_)
				for (int i = 0; i < rayCount_; ++i)
				{
					ring[i].light = 1 + kPieceLight * numbers.EitherWay();
					ring[i].right = progress.displaced * numbers.EitherWay();
					ring[i].down = progress.displaced * numbers.EitherWay();
				}
			const int firstHole = static_cast<int>(numbers.Next() * rayCount_);
			for (int hole = 0; hole < progress.holes; ++hole)
			{
				const int sector = (firstHole + hole) % rayCount_;
				const int ring = 1 + hole % 2;
				pieces_[ring][sector].isMissing = true;
				isJoined_[ring - 1][sector] = isJoined_[ring][sector] = true;
				for (int side : {sector, (sector + 1) % rayCount_})
					rays_[side].length = (std::max)(rays_[side].length, rings_[ring][side] + 3 * kTipLength);
			}
			for (int distance = 0; distance < kDrawnSize * 1.5; ++distance)
				circles_.push_back(CircleAt(distance));
		}

		// The value at a distance from the middle, between those of two bends.
		double Star::Along(const std::array<double, kBends>& values, double distance)
		{
			const double at = (std::min)(distance / kBendEvery, kBends - 1.001);
			const int bend = static_cast<int>(at);
			return values[bend] + (values[bend + 1] - values[bend]) * (at - bend);
		}

		Star::Circle Star::CircleAt(double distance) const
		{
			Circle circle = {};
			for (int i = 0; i < rayCount_; ++i)
			{
				const double angle = rays_[i].angle + Along(rays_[i].aside, distance) / (distance + 12);
				circle.angles[i] = angle - floor(angle / kFullTurn) * kFullTurn;
			}
			circle.thickness = kThickAtTip + (kThickAtMiddle - kThickAtTip) * exp(-distance / kThinnerFrom);
			return circle;
		}

		// Behind which ray a point is. part: how far from there to the next one, 0 to 1; width: that angle.
		int Star::SectorOf(double angle, const Circle& circle, double& part, double& width) const
		{
			const auto behind = [](double from, double to) { return to >= from ? to - from : to - from + kFullTurn; };
			int sector = 0;
			double least = kFullTurn;
			for (int i = 0; i < rayCount_; ++i)
			{
				const double itsPart = behind(circle.angles[i], angle);
				if (itsPart < least)
				{
					least = itsPart;
					sector = i;
				}
			}
			width = behind(circle.angles[sector], circle.angles[(sector + 1) % rayCount_]);
			if (width <= 0)
				width = kFullTurn;
			part = Clamped(least / width);
			return sector;
		}

		// How far out a ring is there: it runs straight from one ray to the next.
		double Star::RingAt(int ring, int sector, double part, double width) const
		{
			const double from = rings_[ring][sector];
			const double to = rings_[ring][(sector + 1) % rayCount_];
			const double angle = (std::min)(width, kPi * 0.9);
			return from * to * sin(angle) / (from * sin(part * angle) + to * sin((1 - part) * angle) + 1e-9);
		}

		// beside: how far the point is beside the crack, positive on one side; facesLight: how much that side faces the
		// light, -1 to 1.
		void Star::AddCrack(Effect& effect, double beside, double thickness, double facesLight, double shines)
		{
			if (thickness <= 0)
				return;
			const double away = fabs(beside);
			if (away > 3 * kGlowWidth)
				return;
			const double core = Clamped(thickness / 2 + 0.5 - away);
			effect.light *= 1 - kDarkness * core;
			const double fromEdge = (beside * (facesLight >= 0 ? 1 : -1) - kShineBeside) / kShineWidth;
			const double strength = (0.45 + 0.55 * fabs(facesLight)) * shines * (std::min)(1.0, 0.4 + thickness / 2.5);
			const double shine = strength * exp(-fromEdge * fromEdge);
			const double glow = kGlow * strength * exp(-away * away / (kGlowWidth * kGlowWidth));
			effect.shine = (std::max)(effect.shine, shine + glow);
		}

		void Star::AddTo(Effect& effect, double x, double y) const
		{
			const double right = x - middleX_;
			const double down = y - middleY_;
			const double distance = sqrt(right * right + down * down);
			const Circle& circle = circles_[(std::min)(static_cast<size_t>(distance + 0.5), circles_.size() - 1)];
			double angle = atan2(down, right);
			if (angle < 0)
				angle += kFullTurn;
			Place place;
			place.distance = distance;
			place.sector = SectorOf(angle, circle, place.part, place.width);
			place.next = (place.sector + 1) % rayCount_;
			place.reach = (std::min)(rays_[place.sector].length, rays_[place.next].length);
			AddRings(effect, place, circle.thickness, right, down);
			AddRays(effect, place, circle);
			AddCrumbs(effect, distance, right, down);
		}

		// The rings, and the piece of glass between two of them.
		void Star::AddRings(Effect& effect, const Place& place, double thickness, double right, double down) const
		{
			constexpr double kFarthestAway = 3 * kGlowWidth;
			const double outwards = (right * kLightAcross + down * kLightDown) / (std::max)(place.distance, 1.0);
			int ringsPassed = 0;
			for (int ring = 0; ring < kRings; ++ring)
			{
				if (!isJoined_[ring][place.sector])
					continue;
				const double nearest = (std::min)(rings_[ring][place.sector], rings_[ring][place.next]) *
				                       cos((std::min)(place.width, kPi * 0.9) / 2);
				if (place.distance < nearest - kFarthestAway)
					continue;
				const double at = RingAt(ring, place.sector, place.part, place.width);
				if (place.distance > at)
					ringsPassed = ring + 1;
				if (at <= place.reach && fabs(place.distance - at) < kFarthestAway)
					AddCrack(effect, place.distance - at, kRingThickness * thickness, outwards,
					         Along(rays_[place.sector].shines, at + 40 * place.part));
			}
			const Piece& piece = pieces_[ringsPassed][place.sector];
			if (piece.isMissing)
			{
				effect.light *= kHoleLight;
				effect.right = effect.down = 0;
				return;
			}
			// it moves less where the cracks end, because it isn't loose there
			const double loose = Soft((place.reach - place.distance) / kTipLength);
			effect.light *= 1 + (piece.light - 1) * loose;
			effect.right += piece.right * loose;
			effect.down += piece.down * loose;
		}

		// The two rays beside a point.
		void Star::AddRays(Effect& effect, const Place& place, const Circle& circle) const
		{
			for (const bool isNext : {false, true})
			{
				const int side = isNext ? place.next : place.sector;
				const Ray& ray = rays_[side];
				const double left = ray.length - place.distance;
				const double beside = (isNext ? place.part - 1 : place.part) * place.width * place.distance;
				if (left <= 0 || fabs(beside) > 3 * kGlowWidth)
					continue;
				const double sharp = Soft(left / kTipLength);
				const double itsAngle = circle.angles[side];
				const double facesLight = -sin(itsAngle) * kLightAcross + cos(itsAngle) * kLightDown;
				AddCrack(effect, beside, circle.thickness * (0.35 + 0.65 * sharp), facesLight,
				         Along(ray.shines, place.distance) * sharp);
			}
		}

		// Around the middle there are only crumbs.
		void Star::AddCrumbs(Effect& effect, double distance, double right, double down)
		{
			const double crushed = Soft((kCrumbs - distance) / 5);
			if (crushed <= 0)
				return;
			const int crumbX = static_cast<int>(floor((right + 0.35 * down) / kCrumbSize));
			const int crumbY = static_cast<int>(floor((down - 0.35 * right) / kCrumbSize));
			Numbers crumb(static_cast<uint32_t>(crumbX * 7919 + crumbY * 104729 + 1));
			crumb.Next();
			const double glints = crumb.Next();
			effect.light *= 1 - crushed * (0.35 + 0.5 * crumb.Next());
			effect.shine = (std::max)(effect.shine, crushed * glints * glints);
		}

		// Where the glass is: 1 inside, 0 on the frame.
		class GlassArea
		{
		public:
			GlassArea()
			{
				const Shape& shape = ShapeOf(kRobotScreen);
				for (int i = 0; i < kDrawnPoints; ++i)
				{
					const double at = (i + 0.5) / kDrawnSize;
					across_.push_back(pow(fabs(at - shape.middleX) / shape.halfWidth, shape.roundness));
					down_.push_back(pow(fabs(at - shape.middleY) / shape.halfHeight, shape.roundness));
				}
			}

			double At(int x, int y) const { return Soft((1.02 - across_[x] - down_[y]) / 0.06); }

		private:
			std::vector<double> across_;
			std::vector<double> down_;
		};

		// The stars of a glass. The first one is never in the middle of the face, and each pattern has it on another
		// side; the second one is opposite.
		std::vector<Star> StarsOf(const CrackLook& look)
		{
			const Progress& progress = kProgress[look.stage];
			const Shape& shape = ShapeOf(kRobotScreen);
			Numbers numbers(static_cast<uint32_t>(look.pattern) + 11);
			numbers.Next();
			constexpr double kGoldenTurn = 2.39996;  // from one pattern to the next: that spreads any number evenly
			const double side = look.pattern * kGoldenTurn + 0.6;
			const double out = 0.42 + 0.2 * numbers.Next();
			const auto at = [&](double angle, double reach) {
				return std::pair<double, double>{(shape.middleX + shape.halfWidth * reach * cos(angle)) * kDrawnSize,
				                                 (shape.middleY + shape.halfHeight * reach * sin(angle)) * kDrawnSize};
			};
			const auto first = at(side, out);
			std::vector<Star> stars;
			stars.emplace_back(static_cast<uint32_t>(look.pattern) * 31 + 5, first.first, first.second, progress);
			if (progress.hasSecondStar)
			{
				const auto second = at(side + kPi + 0.7 * numbers.EitherWay(), 0.5 + 0.15 * numbers.Next());
				stars.emplace_back(static_cast<uint32_t>(look.pattern) * 31 + 17, second.first, second.second,
				                   kProgress[kFirstCracks]);
			}
			return stars;
		}
	}

	bool Cracks::Point::ChangesPicture() const
	{
		return light != kWholeLight || shine || right || down;
	}

	Cracks::Cracks(int size, const CrackLook& look) :
		size_(size), look_(look), points_(static_cast<size_t>(size) * size), spans_(size)
	{
		const std::vector<Star> stars = StarsOf(look);
		const GlassArea glass;
		const int part = kDrawnPoints / size;  // so many points of the drawing, each way, become one

		const auto effectAt = [&](int x, int y) {
			Effect sum = {0, 0, 0, 0};
			for (int i = 0; i < part * part; ++i)
			{
				const int drawnX = x * part + i % part;
				const int drawnY = y * part + i / part;
				const double onGlass = glass.At(drawnX, drawnY);
				Effect effect;
				if (onGlass > 0)
					for (const Star& star : stars)
						star.AddTo(effect, drawnX + 0.5, drawnY + 0.5);
				sum.light += 1 + (effect.light - 1) * onGlass;
				sum.shine += effect.shine * onGlass;
				sum.right += effect.right;
				sum.down += effect.down;
			}
			const double each = 1.0 / (part * part);
			return Effect{sum.light * each, sum.shine * each, sum.right * each / part, sum.down * each / part};
		};
		const auto workOutRow = [&](int y) {
			Span& span = spans_[y];
			for (int x = 0; x < size; ++x)
			{
				const Effect effect = effectAt(x, y);
				Point& point = points_[static_cast<size_t>(y) * size + x];
				point.light = static_cast<uint8_t>(std::clamp(effect.light * kWholeLight + 0.5, 0.0, 255.0));
				point.shine = static_cast<uint8_t>(Clamped(effect.shine) * 255 + 0.5);
				point.right = static_cast<int8_t>(std::clamp(lround(effect.right), -127L, 127L));
				point.down = static_cast<int8_t>(std::clamp(lround(effect.down), -127L, 127L));
				if (!point.ChangesPicture())
					continue;
				if (span.to == 0)
					span.from = x;
				span.to = x + 1;
			}
		};
		// a crack has to be there when the shot is heard, so several threads work on it, each on every so many-th row
		std::vector<std::thread> threads;
		for (int first = 0; first < kThreads; ++first)
			threads.emplace_back([&, first] {
				for (int y = first; y < size; y += kThreads)
					workOutRow(y);
			});
		for (std::thread& thread : threads)
			thread.join();
	}

	void Cracks::Draw(uint8_t* picture) const
	{
		const size_t bytes = static_cast<size_t>(size_) * size_ * 4;
		const std::vector<uint8_t> whole(picture, picture + bytes);

		// in which colour the cracks shine: that of the picture on average
		const Shape& shape = ShapeOf(kRobotScreen);
		uint32_t sums[3] = {};
		uint32_t count = 0;
		for (int y = static_cast<int>((shape.middleY - shape.halfHeight / 2) * size_);
		     y < (shape.middleY + shape.halfHeight / 2) * size_; y += kColourEvery)
			for (int x = size_ / 4; x < size_ * 3 / 4; x += kColourEvery)
			{
				const uint8_t* point = &whole[(static_cast<size_t>(y) * size_ + x) * 4];
				for (int colour = 0; colour < 3; ++colour)
					sums[colour] += point[colour];
				++count;
			}
		int shine[3];
		for (int colour = 0; colour < 3; ++colour)
			shine[colour] = static_cast<int>(kDarkShine + kShineOfPicture * sums[colour] / (std::max)(1u, count));

		for (int y = 0; y < size_; ++y)
		{
			const Span& span = spans_[y];
			for (int x = span.from; x < span.to; ++x)
			{
				const Point& point = points_[static_cast<size_t>(y) * size_ + x];
				if (!point.ChangesPicture())
					continue;
				const int fromX = std::clamp(x + point.right, 0, size_ - 1);
				const int fromY = std::clamp(y + point.down, 0, size_ - 1);
				const uint8_t* from = &whole[(static_cast<size_t>(fromY) * size_ + fromX) * 4];
				uint8_t* to = picture + (static_cast<size_t>(y) * size_ + x) * 4;
				for (int colour = 0; colour < 3; ++colour)
					to[colour] = static_cast<uint8_t>((std::min)(
						255, from[colour] * point.light / kWholeLight + shine[colour] * point.shine / 255));
			}
		}
	}

	namespace
	{
		// The cracks that have been worked out last, the newest at the end.
		class KnownCracks
		{
		public:
			std::shared_ptr<const Cracks> Find(int size, const CrackLook& look)
			{
				std::lock_guard<std::mutex> lock(mutex_);
				const auto isIt = [&](const auto& one) { return one->Size() == size && one->LookOfThese() == look; };
				const auto found = std::find_if(kept_.begin(), kept_.end(), isIt);
				if (found == kept_.end())
					return nullptr;
				std::rotate(found, found + 1, kept_.end());
				return kept_.back();
			}

			void Add(std::shared_ptr<const Cracks> cracks)
			{
				std::lock_guard<std::mutex> lock(mutex_);
				if (kept_.size() == kMostKept)
					kept_.erase(kept_.begin());
				kept_.push_back(std::move(cracks));
			}

			void Forget()
			{
				std::lock_guard<std::mutex> lock(mutex_);
				kept_.clear();
			}

			// Whether nobody works them out yet. From now on somebody does, until EndWork.
			bool BeginWork()
			{
				if (isWorking_.exchange(true))
					return false;
				busy_.Set(true);
				return true;
			}
			void EndWork()
			{
				isWorking_ = false;
				busy_.Set(false);
			}

		private:
			std::mutex mutex_;
			std::vector<std::shared_ptr<const Cracks>> kept_;
			std::atomic<bool> isWorking_{false};
			BusyMark busy_;
		};

		// never destroyed: a thread may still use it while the game exits
		KnownCracks& s_known = *new KnownCracks;

		bool IsBroken(const CrackLook& look)
		{
			return look.stage > kWholeGlass && look.stage < kCrackStages;
		}
	}

	std::shared_ptr<const Cracks> SharedCracks(int size, const CrackLook& look)
	{
		if (!IsBroken(look))
			return nullptr;
		if (auto known = s_known.Find(size, look))
			return known;
		auto made = std::make_shared<const Cracks>(size, look);
		s_known.Add(made);
		return made;
	}

	void ForgetCracks()
	{
		s_known.Forget();
	}

	std::shared_ptr<const Cracks> CracksIfReady(int size, const CrackLook& look)
	{
		if (!IsBroken(look))
			return nullptr;
		if (auto known = s_known.Find(size, look))
			return known;
		if (s_known.BeginWork())
			std::thread([size, look] {
				try
				{
					SharedCracks(size, look);
				}
				catch (const std::exception&)  // out of memory: the glass stays whole
				{
				}
				s_known.EndWork();
			}).detach();
		return nullptr;
	}
}

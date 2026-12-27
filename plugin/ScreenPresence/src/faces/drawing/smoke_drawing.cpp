// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See smoke_drawing.h. The ribbon is worked out in slices, from the cigarette upwards: where the middle of each is, how
// wide it is and how much of it is still there. The two edges that follow from this are smoothed, the area between them
// is filled, and its edges get a dark line, like everything in the drawings.
#include "smoke_drawing.h"

#include "../face_file.h"
#include "../geometry.h"
#include "../smoke_trail.h"
#include "coverage.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace face
{
// What makes one kind of smoke different from another. Smoke that is drawn beforehand as a loop has waves that all fit
// into that loop. `a` below is how high a slice is: 0 at the cigarette, 1 at the top.
struct SmokeStyle
{
	double seconds;           // how long a bit of it can be seen
	double slowWaveSeconds;   // of the swaying
	double quickWaveSeconds;
	double curlSeconds;       // how often it turns its narrow side to us
	double rise;              // how far it rises: rise * a ^ riseBend
	double riseBend;
	double aside;             // how far it drifts to the right: aside * a ^ asideBend
	double asideBend;
	double swayBelow;         // how far it sways: swayBelow * a + sway * a ^ swayBend
	double sway;
	double swayBend;
	float brightness;
	bool isSteam;             // that is wide in the middle, and has no dark edges
};

namespace
{
	constexpr double kLoopSeconds = kSmokeLoopSteps * kStepSeconds;

	constexpr SmokeStyle kCigarette = {
		kLongestSmokeSeconds,
		1.9, 0.83, 1.05,  // its waves and its curl
		265, 0.92,        // rise
		10, 1,            // aside
		2, 30, 1.25,      // sway
		142, false};

	// It drifts away to the side, or it would rise through his face.
	constexpr SmokeStyle kCigar = {
		3.0,
		kLoopSeconds / 4, kLoopSeconds / 9, kLoopSeconds / 7,
		285, 1.05,
		-175, 0.9,
		1.5, 20, 1.25,
		119, false};

	constexpr SmokeStyle kSteam = {
		2.6,
		kLoopSeconds / 4, kLoopSeconds / 9, kLoopSeconds / 6,
		215, 0.95,
		6, 1,
		3, 24, 1.1,
		117, true};

	constexpr CurvePoint kFading[] = {{0, 0.5}, {0.03, 1}, {0.5, 1}, {1, 0}};  // how much of a slice is still there
	constexpr CurvePoint kEdgeWidth[] = {{0, 1.8}, {0.1, 3.2}, {0.6, 3.6}, {1, 2}};  // of the dark line, in points
	constexpr float kEdgeStrength = 0.85f;
	constexpr float kEdgeBrightness = 22;
	constexpr double kStrength = 0.88;         // of the whole
	constexpr double kStrengthBelow = 0.35;    // of what is lower than the cigarette
	constexpr double kFollowsSeconds = 0.4;    // so long the smoke goes along with the cigarette
	constexpr int kSlices = 70;
	constexpr int kSlicesPerCorner = 3;        // of the smoothed edge
	constexpr int kMargin = 4;                 // points around it

	struct Slice
	{
		Point middle;
		double width;
		double remains;  // how much of it is still there, from 0 to 1
	};
	typedef std::array<Slice, kSlices> Ribbon;
	typedef std::vector<Point> Line;

	double WidthOf(const SmokeStyle& style, double a, double age, double beat)
	{
		const double curl = fabs(cos(kPi * beat / style.curlSeconds + 0.7 * age));
		if (style.isSteam)
			return (4 + 30 * sin(kPi * pow(a, 0.8))) * (0.45 + 0.55 * curl);
		return (4 + 25 * pow(a, 0.75)) * (0.3 + 0.7 * curl);
	}

	Ribbon MakeRibbon(const SmokeStyle& style, const SmokeSource& source, double time)
	{
		Ribbon ribbon;
		const Point start = PlaceOnTrail(source.trail, time);
		double highest = 1e9;  // it never comes down again
		for (int i = 0; i < kSlices; ++i)
		{
			Slice& slice = ribbon[i];
			const double a = i / (kSlices - 1.0);
			const double age = a * style.seconds;
			const double born = time - age;
			const double beat = born + source.secondsAhead;
			const double follows = exp(-age / kFollowsSeconds);
			const Point from = PlaceOnTrail(source.trail, born);
			const double reach = style.swayBelow * a + style.sway * pow(a, style.swayBend);
			const double sway = sin(2 * kPi * beat / style.slowWaveSeconds + age) +
			                    0.3 * sin(2 * kPi * beat / style.quickWaveSeconds - 0.6 * age);
			slice.middle.x = from.x + (source.from.x - start.x) * follows + style.aside * pow(a, style.asideBend) +
			                 reach * sway;
			highest = (std::min)(highest, from.y + (source.from.y - start.y) * follows -
			                                  style.rise * pow(a, style.riseBend) - 0.02 * i);
			slice.middle.y = highest;
			slice.width = WidthOf(style, a, age, beat);
			slice.remains = Curve(kFading).ValueAt(a);
		}
		return ribbon;
	}

	// The corners of one edge, evened out over their neighbours. side: -0.5 or 0.5.
	Line CornersOfEdge(const Ribbon& ribbon, double side)
	{
		constexpr int kReach = 9;
		constexpr double kSoftness = 2.2;
		Point edge[kSlices];
		for (int i = 0; i < kSlices; ++i)
		{
			const Point before = ribbon[(std::max)(i - 1, 0)].middle;
			const Point after = ribbon[(std::min)(i + 1, kSlices - 1)].middle;
			const double dx = after.x - before.x;
			const double dy = after.y - before.y;
			const double out = side * ribbon[i].width / (hypot(dx, dy) + 1e-9);
			edge[i] = {ribbon[i].middle.x - dy * out, ribbon[i].middle.y + dx * out};
		}
		Line corners;
		for (int i = 0; i < kSlices; i += kSlicesPerCorner)
		{
			Point sum{};
			double weights = 0;
			for (int k = -kReach; k <= kReach; ++k)
			{
				const double weight = exp(-k * k / (2 * kSoftness * kSoftness));
				const Point neighbour = edge[std::clamp(i + k, 0, kSlices - 1)];
				sum.x += neighbour.x * weight;
				sum.y += neighbour.y * weight;
				weights += weight;
			}
			corners.push_back({sum.x / weights, sum.y / weights});
		}
		return corners;
	}

	// Between b and c on a smooth line (Catmull-Rom); a and d are the corners before and after; t: from 0 to 1.
	double Between(double a, double b, double c, double d, double t)
	{
		return 0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t * t * t);
	}

	// A smooth line through these corners, with about one step for each point of the picture.
	Line SmoothLine(const Line& corners)
	{
		constexpr int kFewestSteps = 3;
		Line line;
		for (size_t i = 0; i + 1 < corners.size(); ++i)
		{
			const Point b = corners[i];
			const Point c = corners[i + 1];
			const Point a = i ? corners[i - 1] : b;
			const Point d = i + 2 < corners.size() ? corners[i + 2] : c;
			const int steps = (std::max)(kFewestSteps, static_cast<int>(hypot(c.x - b.x, c.y - b.y)));
			for (int step = 0; step < steps; ++step)
			{
				const double t = static_cast<double>(step) / steps;
				line.push_back({Between(a.x, b.x, c.x, d.x, t), Between(a.y, b.y, c.y, d.y, t)});
			}
		}
		line.push_back(corners.back());
		return line;
	}

	// The part of the picture that the smoke needs.
	PictureArea AreaAround(const Line& one, const Line& other)
	{
		double left = 1e9;
		double top = 1e9;
		double right = -1e9;
		double bottom = -1e9;
		for (const Line* line : {&one, &other})
			for (const Point& point : *line)
			{
				left = (std::min)(left, point.x);
				right = (std::max)(right, point.x);
				top = (std::min)(top, point.y);
				bottom = (std::max)(bottom, point.y);
			}
		PictureArea area;
		area.left = std::clamp(static_cast<int>(floor(left)) - kMargin, 0, kPictureSize);
		area.top = std::clamp(static_cast<int>(floor(top)) - kMargin, 0, kPictureSize);
		area.width = std::clamp(static_cast<int>(ceil(right)) + kMargin + 1, area.left, kPictureSize) - area.left;
		area.height = std::clamp(static_cast<int>(ceil(bottom)) + kMargin + 1, area.top, kPictureSize) - area.top;
		return area;
	}

	// Lays a dark line over an edge. tones: how bright each point is (times its cover); cover: how much it covers.
	void DrawEdge(const Line& edge, const PictureArea& area, std::vector<float>& tones, std::vector<float>& cover)
	{
		Coverage line(area);
		for (size_t i = 0; i + 1 < edge.size(); ++i)
			line.Stroke(edge[i], edge[i + 1], Curve(kEdgeWidth).ValueAt((i + 0.5) / (edge.size() - 1)) / 2);
		const std::vector<float>& drawn = line.Values();
		for (size_t i = 0; i < tones.size(); ++i)
		{
			const float strength = kEdgeStrength * drawn[i];
			tones[i] += (kEdgeBrightness - tones[i]) * strength;
			cover[i] += (1 - cover[i]) * strength;
		}
	}

	// How much of the smoke is still there at this height of the picture.
	double RemainsAt(const Ribbon& ribbon, double y)
	{
		if (y < ribbon.back().middle.y)
			return 0;
		for (int i = kSlices - 1; i > 0; --i)
		{
			const Slice& upper = ribbon[i];
			const Slice& lower = ribbon[i - 1];
			if (y <= lower.middle.y)
				return upper.remains + (lower.remains - upper.remains) * (y - upper.middle.y) /
				                           (std::max)(1e-6, lower.middle.y - upper.middle.y);
		}
		return kStrengthBelow;
	}
}

void SmokeDrawing::Use(const FaceFile& face)
{
	style_ = face.kind == FaceKind::kArmy ? &kCigar : face.steams ? &kSteam : &kCigarette;
}

void SmokeDrawing::Draw(const Pose& pose)
{
	sprite_ = Sprite{};
	if (pose.smoke.trail.empty())
		return;
	const Ribbon ribbon = MakeRibbon(*style_, pose.smoke, pose.time);
	const Line leftEdge = SmoothLine(CornersOfEdge(ribbon, -0.5));
	const Line rightEdge = SmoothLine(CornersOfEdge(ribbon, 0.5));
	const PictureArea area = AreaAround(leftEdge, rightEdge);
	if (area.width <= 0 || area.height <= 0)
		return;

	Line outline = leftEdge;
	outline.insert(outline.end(), rightEdge.rbegin(), rightEdge.rend());
	Coverage inside(area);
	inside.Fill(outline);
	inside.Soften();
	std::vector<float> cover = inside.Values();
	std::vector<float> tones(cover.size());
	for (size_t i = 0; i < tones.size(); ++i)
		tones[i] = style_->brightness * cover[i];
	if (!style_->isSteam)
	{
		DrawEdge(leftEdge, area, tones, cover);
		DrawEdge(rightEdge, area, tones, cover);
	}

	points_.resize(tones.size() * kNumbersPerPoint);
	for (int y = 0; y < area.height; ++y)
	{
		const float strength = static_cast<float>(kStrength * RemainsAt(ribbon, area.top + y));
		for (int x = 0; x < area.width; ++x)
		{
			const size_t i = static_cast<size_t>(y) * area.width + x;
			points_[i * 2] = static_cast<uint16_t>(tones[i] * strength * 256 + 0.5f);
			points_[i * 2 + 1] = static_cast<uint16_t>(cover[i] * strength * kOpaque + 0.5f);
		}
	}
	sprite_ = {area.left, area.top, area.width, area.height, points_.data()};
}

void SmokeDrawing::GetPuff(const int16_t* grain, SmokePuff& puff) const
{
	const Sprite& smoke = sprite_;
	puff.x = smoke.x / 2;
	puff.y = smoke.y / 2;
	puff.width = smoke.width ? (smoke.x + smoke.width + 1) / 2 - puff.x : 0;
	puff.height = smoke.height ? (smoke.y + smoke.height + 1) / 2 - puff.y : 0;
	const size_t points = static_cast<size_t>(puff.width) * puff.height;
	std::vector<uint32_t> sums(points * kNumbersPerPoint);  // of four points each
	for (int row = 0; row < smoke.height; ++row)
		for (int column = 0; column < smoke.width; ++column)
		{
			const int x = smoke.x + column;
			const int y = smoke.y + row;
			const uint16_t* point = smoke.points + (static_cast<size_t>(row) * smoke.width + column) * kNumbersPerPoint;
			const int brightness = point[0];
			const size_t place = static_cast<size_t>(y / 2 - puff.y) * puff.width + x / 2 - puff.x;
			uint32_t* sum = &sums[place * kNumbersPerPoint];
			// with the grain of the paper, as in the whole picture
			sum[0] += brightness + (grain[static_cast<size_t>(y) * kPictureSize + x] * brightness >> 16);
			sum[1] += point[1];
		}
	puff.points.resize(sums.size());
	for (size_t i = 0; i < sums.size(); i += kNumbersPerPoint)
	{
		const double cover = sums[i + 1] / (4 * 65535.0);
		const double brightness = cover > 0 ? (std::min)(255.0, sums[i] / (4 * 256.0) / cover + 0.5) : 0;
		puff.points[i] = static_cast<uint8_t>(brightness);
		puff.points[i + 1] = static_cast<uint8_t>(cover * 255 + 0.5);
	}
}
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See swinging_parts.h. The numbers of the springs were chosen by eye, in previews of the faces. In the comments
// "faster" means: moved further than in the drawing before.
#include "swinging_parts.h"

#include "../face_file.h"

#include <algorithm>
#include <cmath>

namespace face
{
namespace
{
	constexpr int kPartsOfStep = 4;  // a drawing is too long for the springs to be worked out in one go

	// ---- the soldier's chin straps
	struct StrapNumbers
	{
		double swingSeconds;
		double length;   // in points
		double shift;    // of the sway in the wind, in seconds
	};
	constexpr StrapNumbers kStraps[2] = {{0.85, 220, 0}, {1.1, 350, 1.3}};
	constexpr double kMostStrapDegrees = 9;

	// ---- cigarettes and cigars
	struct CigaretteNumbers
	{
		double stiffness;
		double damping;
		double pushByDown;
		double pushByTurn;
	};
	constexpr CigaretteNumbers kCigarette = {0.055, 0.22, 0.5, 1.2};  // hangs from his lip as on a soft spring
	constexpr CigaretteNumbers kCigar = {0.1, 0.36, 0.15, 0};         // the soldier holds his more firmly

	int Rounded(double value)
	{
		return static_cast<int>(floor(value + 0.5));
	}
}

void Spring::Move(double stiffness, double damping, double rest, double push)
{
	for (int part = 0; part < kPartsOfStep; ++part)
	{
		speed += stiffness * (rest - at) - damping * speed + push;
		at += speed;
	}
}

HangingParts SwingingParts::Next(const FaceFile& face, const Head& head, int mouth, double time, bool starts)
{
	if (starts)
	{
		*this = SwingingParts{};
		lastHead_ = head;
	}
	const double turned = head.leanDegrees - lastHead_.leanDegrees;
	const double right = head.right - lastHead_.right;
	const double down = head.down - lastHead_.down;
	lastHead_ = head;
	HangingParts parts;
	parts.earringDegrees = MoveEarrings(turned, right, head.leanDegrees);
	if (face.kind == FaceKind::kMarilyn)
		MoveHair(turned, right, down, parts);
	parts.hatJump = MoveHat(down);
	if (face.kind == FaceKind::kArmy)
		MoveStraps(face, head, time, parts);
	MoveNeckerchief(turned, right, down, parts);
	parts.cigaretteDegrees = MoveCigarette(face, mouth, turned, down);
	return parts;
}

// Her earrings hang straight down, however she holds her head, and swing when it gets faster or slower to the side.
double SwingingParts::MoveEarrings(double turned, double right, double leanDegrees)
{
	constexpr double kMostDegrees = 16;
	constexpr double kPerDegree = 2.4;  // points that her ears move when her head leans by a degree
	const double aside = right + kPerDegree * turned;
	const double faster = aside - lastAside_;
	lastAside_ = aside;
	earrings_.Move(0.045, 0.035, 0, -0.1375 * faster);
	return std::clamp(earrings_.at, -kMostDegrees, kMostDegrees) - leanDegrees;
}

// Her hair stays behind when her head moves, as on soft springs, and follows a little later.
void SwingingParts::MoveHair(double turned, double right, double down, HangingParts& parts)
{
	constexpr double kMostEnds = 2.2;
	constexpr double kMostCurl = 1.8;
	const double pull = right + 2.2 * turned + 0.35 * down;
	hairEnds_.Move(0.045, 0.05, 0, -0.05 * pull);
	curl_.Move(0.075, 0.07, 0, -0.045 * pull);
	parts.hairEndsDegrees = std::clamp(hairEnds_.at, -kMostEnds, kMostEnds);
	parts.curlDegrees = std::clamp(curl_.at, -kMostCurl, kMostCurl);
}

// A hat lags a little behind when his head moves up or down.
int SwingingParts::MoveHat(double down)
{
	constexpr double kLowest = -4;
	constexpr double kHighest = 7;
	const double faster = down - lastDown_;
	lastDown_ = down;
	hat_.Move(0.07, 0.2, 0, 0.085 * faster);
	return Rounded(std::clamp(hat_.at, kLowest, kHighest));
}

// The straps hang from the helmet, lag behind and swing out; a light wind moves them too.
void SwingingParts::MoveStraps(const FaceFile& face, const Head& head, double time, HangingParts& parts)
{
	const double lean = head.leanDegrees * kPi / 180;
	for (int i = 0; i < 2; ++i)
	{
		StrapSwing& strap = straps_[i];
		const StrapNumbers& numbers = kStraps[i];
		const Point hook = {face.straps[i].hook.x - face.leanPoint.x, face.straps[i].hook.y - face.leanPoint.y};
		const Point here = {head.right - lean * hook.y, head.down + lean * hook.x};
		if (!strap.isKnown)
		{
			strap.hook[0] = here;
			strap.hook[1] = here;
			strap.isKnown = true;
		}
		const double fasterRight = here.x - 2 * strap.hook[1].x + strap.hook[0].x;
		const double fasterDown = here.y - 2 * strap.hook[1].y + strap.hook[0].y;
		strap.hook[0] = strap.hook[1];
		strap.hook[1] = here;
		const double stiffness = pow(2 * kPi / (numbers.swingSeconds / kStepSeconds * kPartsOfStep), 2);
		const double rest = 0.55 * head.leanDegrees + 0.7 * sin(2 * kPi * (time + numbers.shift) / 3.7);
		const double pushDegrees = (1.5 * fasterRight + 0.45 * fasterDown) * 180 / kPi / numbers.length;
		strap.spring.Move(stiffness, 0.055, rest, 0.0875 * pushDegrees);
		strap.spring.at = std::clamp(strap.spring.at, -kMostStrapDegrees, kMostStrapDegrees);
		parts.strapDegrees[i] = strap.spring.at;
	}
}

// The ends of its knot, and its front.
void SwingingParts::MoveNeckerchief(double turned, double right, double down, HangingParts& parts)
{
	constexpr double kStiffness = 0.03;
	constexpr double kDamping = 0.1;
	constexpr double kMostKnot = 0.09;
	constexpr double kMostFront = 9;
	knot_.Move(kStiffness, kDamping, 0, (0.02 * turned + 0.012 * down) / kPartsOfStep);
	front_.Move(kStiffness, kDamping, 0, (turned - 0.5 * right) / kPartsOfStep);
	parts.neckerchiefKnot = std::clamp(knot_.at, -kMostKnot, kMostKnot);
	parts.neckerchiefFront = std::clamp(front_.at, -kMostFront, kMostFront);
}

int SwingingParts::MoveCigarette(const FaceFile& face, int mouth, double turned, double down)
{
	constexpr double kLowest = kFirstCigaretteAngle;
	constexpr double kHighest = kFirstCigaretteAngle + kCigaretteAngles - 1;
	const CigaretteNumbers& numbers = face.kind == FaceKind::kArmy ? kCigar : kCigarette;
	const double push = numbers.pushByDown * down - numbers.pushByTurn * turned;
	cigarette_.Move(numbers.stiffness, numbers.damping, face.rests[mouth].restingDegrees, -push / kPartsOfStep);
	return Rounded(std::clamp(cigarette_.at, kLowest, kHighest));
}
}

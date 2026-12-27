// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What all faces have in common: how large their pictures are, how long one drawing is seen, and the mouths, eyes and
// brows that a face file has drawings of.
//
// The order of the mouths and eyes is part of the file format: a step of a line names a drawing by its place in these
// lists. The tools that make the files have the same lists (tools/screenpresence/faces/acting/vocabulary.py). Add at
// the end, and in both.
#pragma once

namespace face
{
// ---- the picture

constexpr int kPictureSize = 1024;       // points on each side of a robot's picture
constexpr int kPictureLevels = 11;       // it and its smaller copies, down to 1 x 1
constexpr int kBigScreenLevels = 4;      // the same for the picture on the big screen in the penthouse
constexpr int kToneCount = 2048;         // steps of 1/8 from brightness 0 to 255; the file has a colour for each
constexpr int kTonesPerBrightness = 8;

// ---- time

constexpr double kStepSeconds = 0.08;    // one drawing is seen this long: 12.5 a second, as cartoons do

// ---- mouths

enum Mouth
{
	kMouthClosed,
	kMouthTeeth,  // clenched
	kMouthEe,
	kMouthCh,
	kMouthN,
	kMouthSmall,  // from here to kMouthBig: further and further open
	kMouthHalf,
	kMouthWide,
	kMouthBig,
	kMouthOh,
	kMouthOoh,
	kMouthW,
	kMouthR,
	kMouthFv,
	kMouthL,
	kMouthTh,
	kMouthShapes
};
constexpr int kGrim = kMouthShapes;            // added to one of them: the same mouth without the smile
constexpr int kMouthCount = 2 * kMouthShapes;  // first all with a smile, then all without

// Shut eyes over a mouth that is so far open look like laughing: nobody blinks or squeezes his eyes shut with one.
constexpr bool IsWideOpen(int mouth)
{
	return mouth % kGrim == kMouthWide || mouth % kGrim == kMouthBig;
}

// ---- eyes. Left and right are the sides of the picture, not his own.

enum Eyes
{
	kEyesOpen,
	kEyesHalf,  // on the way to shut
	kEyesShut,
	kEyesLeft,
	kEyesRight,
	kEyesUp,
	kEyesDown,
	kEyesWide,
	kEyesHappy,
	kEyesStern,
	kEyesSad,
	kEyesLazy,
	kEyesLazyLeft,
	kEyesWink,
	kEyesHalfLeft,  // open eyes on their way to a side, and further there than kEyesLeft and kEyesRight
	kEyesHalfRight,
	kEyesFarLeft,
	kEyesFarRight,
	kEyesNarrowLeft,  // narrowed eyes that look to a side
	kEyesNarrowRight,
	kEyesCount
};

// ---- brows

constexpr int kLowestBrow = -16;  // so far down and up a brow can be, in points of the picture
constexpr int kHighestBrow = 20;
constexpr int kMostBrowTurn = 2;  // how far a brow can be turned: -2 is sorrow, 2 is anger
constexpr int kBrowTurns = 2 * kMostBrowTurn + 1;

// ---- what else a face may have

constexpr int kLowestHat = -20;  // so far down and up a hat or helmet can be, with its jumps
constexpr int kHighestHat = 26;

// How the lips hold a cigarette: shut around it; open, with its end behind the lip; open, with all of its end seen.
constexpr int kCigaretteHolds = 3;
constexpr int kFirstCigaretteAngle = -5;  // degrees; there is a drawing for every one from here on
constexpr int kCigaretteAngles = 30;

// ---- what can happen to a picture, in drawings

constexpr int kTearSteps = 6;     // it is torn for so long while it changes its colour
constexpr int kOffSteps = 9;      // it shrinks to a line and a dot, as on an old television; the last one is black
constexpr int kFacelessStep = 3;  // from this one of them on nothing of the face can be seen

// After so many drawings the smoke of a cigar and the steam of a mug are the same again.
constexpr int kSmokeLoopSteps = 95;
}

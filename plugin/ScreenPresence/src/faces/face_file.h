// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Reads a face: ScreenPresence_<Name>.dat, which lies beside the plugin. It holds everything about one kind of robot:
// cut-out drawings of the parts of his face, the colours, the wall behind him, and how he moves in every one of his
// lines. docs/FACE-FILES.md describes the format; the tools write it (tools/screenpresence/faces/export).
#pragma once

#include "drawing/earrings_and_straps.h"
#include "drawing/sprite_painting.h"
#include "geometry.h"
#include "manners.h"
#include "spoken_line.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace face
{
// What the first 8 bytes of the file say: which parts it holds, in which order.
enum class FaceKind
{
	kVictor,  // VICTOR03: a cigarette with smoke, a neckerchief
	kJane,    // JANE0002: earrings, hair over her face, a flower
	kMarilyn, // MARILYN2: earrings, hair that swings, a big curl over one eye, reds of her own
	kPolice,  // POLICE02: a hat that sits loosely
	kArmy,    // ARMY0002: a helmet with loose chin straps, a cigar
	kCommon   // FACE0002: only what every face has, and maybe steam or a big screen: Yes Man, Muggy, the damaged robots
};

// Where a cigarette or cigar is while the mouth has a certain shape.
struct CigaretteRest
{
	int right;             // how far it goes along with the lips, in points
	int down;
	int hold;              // how the lips hold it: 0 to kCigaretteHolds - 1
	float restingDegrees;  // how far it hangs down when nothing moves
};
static_assert(sizeof(CigaretteRest) == 16, "the layout of the face files");

// The big screen on a wall of the penthouse, on which Yes Man's face is a part of a larger picture.
struct BigScreen
{
	int width = 0;                     // of the picture on it
	int height = 0;
	const uint8_t* picture = nullptr;  // without him: blue, green, red
	Point middleOnIt{};                // where the middle of his face is on it
	double size = 1;                   // how large he is on it: 1 is as large as on a robot
	double sameTone = 1;               // the brightness of his drawing that is as light as the screen itself
	Point middleOfFace{};              // that middle in the upright drawing
};

struct FaceFile
{
	FaceKind kind = FaceKind::kVictor;
	const Manners* manners = &kFriendly;
	std::vector<const SpokenLine*> lines;

	// ---- the picture

	const float* colours = nullptr;       // red, green, blue for each of kToneCount tones
	const float* alertColours = nullptr;  // the same while he fights; null: face_colours.cpp has a table for this face
	const uint16_t* wall = nullptr;       // what is behind him: brightness * 256
	const int16_t* grain = nullptr;       // of the paper: a point is lighter by so many 1/65536 of its brightness
	Point leanPoint{470, 610};            // his head leans around this

	// ---- the parts that every face has; those of the common kind may be empty

	Sprite head;                        // Jane's and Marilyn's is their hair, behind their faces
	Sprite mouths[kMouthCount];         // with the jaw, where that moves
	Sprite eyes[kEyesCount];
	Sprite brows[2 * kBrowTurns];       // the left one with each turn, then the right one; with a hat: both at once
	Sprite front;                       // over the mouth: nose and folds; hair that lies over a face

	// ---- parts that only some have

	Sprite hats[kBrowTurns];            // the policeman's hat, the soldier's helmet: with each turn
	Sprite helmetInsides[kBrowTurns];
	ChinStrap straps[2];                // the first one hangs behind his head
	Sprite wrinkles;                    // on the soldier's forehead, while his brows are up

	Sprite skin;                        // of Jane's and Marilyn's face
	Sprite flower;
	Earring earrings[2];
	SwingingHair hairEnds[2];           // of Marilyn: the left one and the right one, behind everything else
	SwingingHair curl;                  // in front of everything else

	Sprite neckerchief;
	Sprite lips[kMouthCount];           // of Victor: what is in front of the cigarette

	Sprite cigarettes[kCigaretteHolds * kCigaretteAngles];  // for each hold all angles; the soldier has one hold
	CigaretteRest rests[kMouthCount] = {};
	Point cigaretteHold{604, 514.5};    // where the lips hold it, with a closed mouth; Victor's own numbers
	Point cigaretteEnd{703, 519};       // where its smoke comes from; for Muggy both are his mug

	bool steams = false;                // a face of the common kind with a hot mug
	bool hasBigScreen = false;
	BigScreen bigScreen;

	// The file itself: most of the above points into it. Several robots with the same face share it.
	std::shared_ptr<const std::vector<uint8_t>> bytes;

	// The line that belongs to a recording (its name in lower case, without extension); null if this face doesn't say
	// it.
	const SpokenLine* FindLine(const char* voiceFile) const;

	// Whether smoke or steam rises from him.
	bool Smokes() const;

	// Whether the left brow of an expression stands for something on his head.
	bool WearsHat() const { return kind == FaceKind::kPolice || kind == FaceKind::kArmy; }
};

// Reads the file and checks everything that the drawing relies on. False if it is missing or damaged, or if this isn't
// a face file; `face` can't be used then. Any thread; throws std::bad_alloc.
bool ReadFaceFile(const std::wstring& path, FaceFile& face);
}

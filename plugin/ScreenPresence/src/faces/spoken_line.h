// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// A line that a face can say, as it lies in the face file (docs/FACE-FILES.md): what he does in every step of it,
// worked out by the tools from the voice. Plain data; nothing is converted when a file is read.
#pragma once

#include "pose.h"

#include <cstdint>

namespace face
{
// One drawing of a line; it is seen for kStepSeconds.
struct LineStep
{
	uint8_t mouth;
	uint8_t eyes;
	int8_t leftBrowUp;  // brows as in the struct Brows
	int8_t leftBrowTurn;
	int8_t rightBrowUp;
	int8_t rightBrowTurn;
	uint8_t waits;  // 1: his voice isn't there yet, and he goes on with what he did before
	uint8_t unused;
	float leanDegrees;  // the head, as in the struct Head
	float right;
	float down;

	// The same numbers as a pose has them.
	Expression GetExpression() const
	{
		return {mouth, eyes, {{leftBrowUp, leftBrowTurn}, {rightBrowUp, rightBrowTurn}}};
	}

	Head GetHead() const { return {leanDegrees, right, down}; }
};
static_assert(sizeof(LineStep) == 20, "the layout of the face files");

// The head of a line; its steps follow it in the file.
struct SpokenLine
{
	char voiceFile[80];  // the name of the recording: lower case, without its extension
	float seconds;       // how long that is
	uint32_t stepCount;

	const LineStep* Steps() const { return reinterpret_cast<const LineStep*>(this + 1); }
};
static_assert(sizeof(SpokenLine) == 88, "the layout of the face files");
}

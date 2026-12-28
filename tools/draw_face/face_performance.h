// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// A face that acts and is drawn, moment by moment, with things that happen to it on cue. In the game its robot
// (src/robots) does the same with what happens there.
#pragma once

#include "faces/acting/face_acting.h"
#include "faces/drawing/face_drawing.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// Something that happens at that second; draw_face.cpp has the list of what there is.
struct Cue
{
	std::string what;
	double at;
};

class FacePerformance
{
public:
	enum class Result
	{
		kNothing,  // the picture stays as it is
		kDrawn,
		kSnow      // the robot gets another face, and shows snow meanwhile
	};

	// Throws a std::runtime_error if the file can't be used, or has no big screen.
	FacePerformance(const std::wstring& faceFile, bool isBigScreen);

	// Whether it blinks and looks around while it says nothing.
	void SetLively(bool isLively) { acting_.options.isLively = isLively; }

	// Throws a std::runtime_error if there is no such line or face.
	void Perform(const Cue& cue, double now);

	// Draws what is to be seen now, if that is something new. The smaller copies come behind the picture.
	Result DrawNext(double now, std::vector<uint8_t>& picture);

	const face::FaceFile& Face() const { return drawing_->Face(); }
	bool IsScreenOn() const { return acting_.IsScreenOn(); }
	int Width() const;
	int Height() const;

private:
	bool PerformOnScreen(const std::string& what);
	bool PerformHit(const std::string& what);
	bool PerformLook(const std::string& what);
	void ChangeFace(const std::string& name, double now);
	void ChangeColour(const std::string& name);
	void BeginAnew();

	std::wstring faceFile_;
	const bool isBigScreen_;
	std::unique_ptr<face::FaceDrawing> drawing_;
	face::FaceActing acting_;
	int hits_ = 0;               // the head jerks to one side, then to the other
	double faceChangedAt_;
};

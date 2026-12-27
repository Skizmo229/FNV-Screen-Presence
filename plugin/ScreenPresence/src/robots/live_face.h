// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// A face that is drawn live, with everything that takes: the one who listens to the voices, the one who acts, the
// thread that draws, the glass that follows the player, and the texture with the result. SoloFace has one, a RobotGroup
// a few that it lends to its robots. All functions are for the game's thread.
//
// In a frame they are called in this order: Listen, Act, SeeFrom, TakePicture.
#pragma once

#include "../faces/acting/face_acting.h"
#include "../faces/face_painter.h"
#include "../faces/line_listener.h"
#include "../glass/view_follower.h"
#include "../screens/screen_texture.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// How bright a face is to be, in percent of the game's own picture. setting: its name in ScreenPresence.ini, which is
// read each time, so that it can be tried out without starting the game again.
int ReadBrightnessPercent(const wchar_t* setting);

// The path of a file that lies beside the plugin.
std::wstring BesidePlugin(const wchar_t* fileName);

class LiveFace
{
public:
	using Target = face::FacePainter::Target;

	// Begins to load a face; nothing if there is one already. brightness: 1 is as light as the game's own picture.
	void Open(const std::wstring& faceFile, double brightness, Target target = Target::kRobot);

	// Gives the thread, the texture and the memory back, without waiting.
	void Close();

	// Whether there is a face, though it may not be loaded yet.
	bool IsOpen() const { return painter_ != nullptr; }

	// How far it is, while it is open: exactly one of these is true.
	bool IsLoading() const { return painter_->IsLoading(); }
	bool IsReady() const { return painter_->IsReady(); }
	bool HasFailed() const { return painter_->HasFailed(); }

	// What is in the face file. Only once it is ready.
	const face::FaceFile& Face() const { return painter_->Face(); }

	// Begins anew, for another robot: with the usual face, and without a picture of the last one.
	void BeginAnew();

	// Hears the voices of this frame, and lets the face say its line. who: what it is called in the log. Returns the
	// time for Act, in seconds: it stands still while its voice is paused.
	double Listen(const face::VoicesNow& voices, const char* who);

	// Asks for the next drawing, if it is time for one. smokeAhead: so many seconds its smoke is ahead of faceTime.
	void Act(double faceTime, double smokeAhead = 0);

	// From where the player sees the glass now, and how the picture rolls behind it.
	void SeeFrom(const crt_glass::View& view, double now);

	// Puts a finished picture into the texture. True if there was one.
	bool TakePicture();

	// It has a line, though its voice may not be heard yet.
	bool IsTalking() const { return listener_.IsBusy(); }

	// What happens to the robot is told to the acting.
	face::FaceActing& Acting() { return acting_; }

	// The texture with the picture.
	ScreenTexture& Screen() { return screen_; }
	const ScreenTexture& Screen() const { return screen_; }

	// How long a drawing takes, on average; 0 if it isn't open.
	double MsPerDrawing() const { return painter_ ? painter_->MsPerDrawing() : 0; }

private:
	Target target_ = Target::kRobot;
	std::unique_ptr<face::FacePainter> painter_;
	face::FaceActing acting_;
	face::LineListener listener_;
	crt_glass::ViewFollower viewFollower_;
	ScreenTexture screen_;
	std::vector<uint8_t> picture_;
};

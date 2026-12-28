// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See face_performance.h.
#include "face_performance.h"

#include "faces/drawing/smaller_copies.h"
#include "faces/face_limits.h"
#include "robots/face_changes.h"
#include "robots/faceless_pictures.h"

#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace
{
	constexpr double kNever = -99;

	// While a robot gets another face: so long there is snow, and at its end the picture slips.
	constexpr double kSnowSeconds = 1.9;
	constexpr double kSlipAfter = 1.7;

	// The number behind the colon of "look:-2".
	int NumberIn(const std::string& what)
	{
		return atoi(what.c_str() + what.find(':') + 1);
	}

	bool BeginsWith(const std::string& what, const char* beginning)
	{
		return what.compare(0, strlen(beginning), beginning) == 0;
	}

	std::unique_ptr<face::FaceDrawing> Load(const std::wstring& faceFile, const face::FaceLook& look = {})
	{
		auto drawing = std::make_unique<face::FaceDrawing>();
		if (!drawing->Load(faceFile, look))
			throw std::runtime_error("can't use this face file");
		return drawing;
	}

	// "usual", "amber", "green", "blue", or six hexadecimal digits such as FF8800.
	face::ScreenColour ColourWithName(const std::string& name)
	{
		if (name == "usual")
			return face::kUsualScreen;
		if (name == "amber")
			return face::kAmberScreen;
		if (name == "green")
			return face::kGreenScreen;
		if (name == "blue")
			return face::kBlueScreen;
		char* end = nullptr;
		const unsigned long number = strtoul(name.c_str(), &end, 16);
		if (name.size() != 6 || *end)
			throw std::runtime_error("there is no such colour");
		return {false, static_cast<uint8_t>(number >> 16), static_cast<uint8_t>(number >> 8),
		        static_cast<uint8_t>(number)};
	}

	// The snow so many seconds after a robot has been given another face: size x size points.
	void DrawSnow(double seconds, int size, std::vector<uint8_t>& picture)
	{
		constexpr int kPart = 4;  // it is drawn so many times smaller
		constexpr uint32_t kSomeRobot = 2;
		const int smallSize = size / kPart;
		std::vector<uint32_t> snow(static_cast<size_t>(smallSize) * smallSize);
		FacelessPictures::Draw(FaceChanges::PictureAt(seconds, false, kSomeRobot), smallSize, snow.data(),
		                       face::kUsualScreen);
		picture.resize(static_cast<size_t>(size) * size * face::kBytesPerPoint);
		uint32_t* point = reinterpret_cast<uint32_t*>(picture.data());
		for (int y = 0; y < size; ++y)
		{
			for (int x = 0; x < size; ++x)
				*point++ = snow[static_cast<size_t>(y / kPart) * smallSize + x / kPart];
		}
	}
}

FacePerformance::FacePerformance(const std::wstring& faceFile, bool isBigScreen) :
	faceFile_(faceFile), isBigScreen_(isBigScreen), drawing_(Load(faceFile)), faceChangedAt_(kNever)
{
	if (isBigScreen && !Face().hasBigScreen)
		throw std::runtime_error("this face has no big screen");
	acting_.UseManners(*Face().manners);
}

int FacePerformance::Width() const
{
	return isBigScreen_ ? Face().bigScreen.width : face::kPictureSize;
}

int FacePerformance::Height() const
{
	return isBigScreen_ ? Face().bigScreen.height : face::kPictureSize;
}

void FacePerformance::Perform(const Cue& cue, double now)
{
	const int side = hits_++ % 2 ? -1 : 1;
	if (cue.what == "hurt")
		acting_.Hit(side);
	else if (cue.what == "bash")
	{
		acting_.Hit(side, true);
		acting_.Slip(0.75, 0.65);
	}
	else if (BeginsWith(cue.what, "boot:"))
		ChangeFace(cue.what.substr(strlen("boot:")), now);
	else if (BeginsWith(cue.what, "colour:"))
		ChangeColour(cue.what.substr(strlen("colour:")));
	else if (!PerformOnScreen(cue.what) && !PerformLook(cue.what))
	{
		const face::SpokenLine* line = Face().FindLine(cue.what.c_str());
		if (!line)
			throw std::runtime_error("no such line: " + cue.what);
		acting_.Say(*line, now);
	}
}

// What happens to the screen itself. False if it isn't that.
bool FacePerformance::PerformOnScreen(const std::string& what)
{
	if (what == "fight" || what == "calm")
		acting_.Alert(what == "fight");
	else if (what == "slip")
		acting_.Slip(0.6, 0.8);
	else if (what == "glitch")
		acting_.Slip(0.95, 0.65);
	else if (what == "off" || what == "on")
		acting_.SwitchScreen(what == "on");
	else if (what == "dies")
	{
		acting_.situation.isDying = true;
		acting_.Hit(1);
	}
	else
		return false;
	return true;
}

// Where the robot looks. What is to its right is on the left of the picture.
bool FacePerformance::PerformLook(const std::string& what)
{
	face::Gaze& gaze = acting_.situation.gaze;
	if (what == "wary" || what == "trust")
		acting_.situation.isSuspicious = what == "wary";
	else if (BeginsWith(what, "look:"))
	{
		gaze.follows = true;
		gaze.aside = false;
		gaze.side = NumberIn(what);
	}
	else if (BeginsWith(what, "turn:"))
	{
		gaze.side = NumberIn(what);
		gaze.aside = gaze.side != 0;
	}
	else
		return false;
	return true;
}

void FacePerformance::ChangeFace(const std::string& name, double now)
{
	const std::wstring folder = faceFile_.substr(0, faceFile_.find_last_of(L"\\/") + 1);
	faceFile_ = folder + L"ScreenPresence_" + std::wstring(name.begin(), name.end()) + L".dat";
	drawing_ = Load(faceFile_);
	BeginAnew();
	faceChangedAt_ = now;
}

void FacePerformance::ChangeColour(const std::string& name)
{
	drawing_ = Load(faceFile_, {1, ColourWithName(name)});
	BeginAnew();
}

// The lines of the last drawing are gone with it.
void FacePerformance::BeginAnew()
{
	acting_ = face::FaceActing{};
	acting_.UseManners(*Face().manners);
}

FacePerformance::Result FacePerformance::DrawNext(double now, std::vector<uint8_t>& picture)
{
	face::Pose pose;
	if (!acting_.Next(now, Face(), pose))
		return Result::kNothing;
	const double sinceChange = now - faceChangedAt_;
	if (sinceChange < kSnowSeconds)
	{
		DrawSnow(sinceChange, face::kPictureSize, picture);
		if (sinceChange > kSlipAfter)
			acting_.Slip(0.9, 0.7);
		return Result::kSnow;
	}
	if (isBigScreen_)
		drawing_->DrawBigScreen(pose, picture);
	else
		drawing_->Draw(pose, picture);
	return Result::kDrawn;
}

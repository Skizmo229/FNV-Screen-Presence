// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See live_face.h.
#include "live_face.h"

#include "../settings/config.h"
#include "../util/clock.h"
#include "../util/paths.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>

namespace
{
	constexpr int kDarkestPercent = 10;
	constexpr int kBrightestPercent = 400;

	// A drawing is on the screen about this much later than it is asked for.
	constexpr double kDrawnLaterSeconds = 0.02;
}

int ReadBrightnessPercent(const wchar_t* setting)
{
	wchar_t text[16];
	GetPrivateProfileStringW(L"ScreenPresence", setting, L"100", text, static_cast<DWORD>(std::size(text)),
	                         SettingsFile().c_str());
	return std::clamp(_wtoi(text), kDarkestPercent, kBrightestPercent);
}

std::wstring BesidePlugin(const wchar_t* fileName)
{
	return PluginFolder() + L"\\" + fileName;
}

void LiveFace::Open(const std::wstring& faceFile, const face::FaceLook& look, Target target)
{
	if (painter_)
		return;
	target_ = target;
	painter_ = std::make_unique<face::FacePainter>(faceFile, look, target);
}

void LiveFace::Close()
{
	face::Retire(painter_);
	screen_.Free();
	std::vector<uint8_t>().swap(picture_);
}

void LiveFace::BeginAnew()
{
	acting_ = face::FaceActing{};
	listener_.Reset();
	viewFollower_ = crt_glass::ViewFollower{};
	painter_->Drop();
}

double LiveFace::Listen(const face::VoicesNow& voices, const char* who)
{
	acting_.UseManners(*Face().manners);
	const double faceTime = listener_.FaceTime(Now());
	listener_.Update(acting_, Face(), faceTime, voices, who);
	return faceTime;
}

void LiveFace::Act(double faceTime, double smokeAhead)
{
	acting_.options.smokes = g_config.smoke;
	acting_.options.damagedSlip = g_config.brokenGlitches / 100.0;
	face::Pose pose;
	if (!acting_.Next(faceTime + kDrawnLaterSeconds, Face(), pose))
		return;
	pose.smoke.secondsAhead = smokeAhead;
	painter_->Ask(pose);
}

void LiveFace::SeeFrom(const crt_glass::View& view, double now)
{
	if (viewFollower_.Follow(view, now))
		painter_->Turn(viewFollower_.Current());
}

bool LiveFace::TakePicture()
{
	if (!painter_->Take(picture_))
		return false;
	const face::BigScreen& big = Face().bigScreen;
	const bool hasTexture = target_ == Target::kBigScreen ?
	                            screen_.EnsureSize(big.width, big.height, face::kBigScreenLevels) :
	                            screen_.EnsureSize(face::kPictureSize, face::kPictureSize, face::kPictureLevels);
	if (!hasTexture)
		return false;
	screen_.Upload(picture_);
	return true;
}

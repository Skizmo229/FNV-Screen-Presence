// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See camera_wall.h.
#include "camera_wall.h"

#include "../../faces/geometry.h"
#include "../../util/random.h"

#include <algorithm>
#include <cmath>

namespace
{
	// The screens that can be seen from somewhere in the room, see kScreenPlaces.
	constexpr int kVisibleLargeScreens[] = {1, 2};
	constexpr int kVisibleSmallScreens[] = {4, 5};
	constexpr int kVisibleScreens[] = {1, 2, 4, 5};
	constexpr int kHiddenLargeScreen = 0;

	// How a screen changes to another camera: the old picture rolls, then there is snow, then the new one settles.
	constexpr double kSnowAfter = 0.12;
	constexpr double kSnowUntil = 0.3;
	constexpr double kSettledAfter = 0.75;
	constexpr double kOldPictureUnsettled = 0.3;

	// How a camera turns: what is seen of its view goes from side to side. It rests for a while at both ends, because
	// it would go further than it is let. All are shares of the view.
	constexpr double kStartInMiddle = 0.5 - kPartOfViewSeen / 2;
	constexpr double kFarthestAside = 0.45 - kPartOfViewSeen / 2;
	constexpr double kBeyondTheEnds = 1.5;
	constexpr double kSway = 0.02;  // up and down
	constexpr double kSwaySpeed = 3.7;
}

CameraWall::CameraWall(const CameraSettings& settings) : settings_(settings)
{
	for (int i = 0; i < kCameraScreens; ++i)
	{
		Screen& screen = screens_[i];
		screen.view = i;
		screen.turnStart = RandomBetween(0, 1);
		screen.turnSeconds = RandomBetween(18, 30);
		screen.seed = RandomBetween(0, 100);
	}
	switching_ = {settings.switchEverySeconds, RandomBetween(3, 7)};
	losing_ = {settings.lostEverySeconds, RandomBetween(10, 25)};
	turn_ = static_cast<unsigned>(RandomIndex(2));
}

void CameraWall::Recurring::SetInterval(int seconds, double now)
{
	if (everySeconds == seconds)
		return;
	everySeconds = seconds;
	nextAt = now + seconds * RandomBetween(0.3, 1);
}

void CameraWall::Recurring::PlanNext(double now)
{
	nextAt = now + everySeconds * RandomBetween(0.6, 1.5);
}

void CameraWall::Update(double now, const CameraSettings& settings)
{
	settings_ = settings;
	switching_.SetInterval(settings.switchEverySeconds, now);
	losing_.SetInterval(settings.lostEverySeconds, now);
	if (switching_.IsDue(now))
	{
		SwitchCameras(now);
		switching_.PlanNext(now);
	}
	if (losing_.IsDue(now))
	{
		LoseSignal(now);
		losing_.PlanNext(now);
	}
}

// One of the screens that can be seen changes its camera, a large one and a small one in turn. The large ones only
// change with each other, or with the one that nobody sees: the views of the others would be blurred there.
void CameraWall::SwitchCameras(double now)
{
	const bool isLarge = turn_++ % 2 == 0;
	const size_t which = RandomIndex(2);
	if (!isLarge)
	{
		ShowFreeView(kVisibleSmallScreens[which], now);
		return;
	}
	const int screen = kVisibleLargeScreens[which];
	const int otherVisible = kVisibleLargeScreens[1 - which];
	const int other = RandomIndex(3) ? kHiddenLargeScreen : otherVisible;
	const int view = screens_[screen].view;
	const int viewOfOther = screens_[other].view;
	Show(viewOfOther, screen, now);
	Show(view, other, now);
	for (int smallScreen : kVisibleSmallScreens)
		if (screens_[smallScreen].view == viewOfOther)
			ShowFreeView(smallScreen, now);
}

// A small screen changes to a camera that isn't to be seen anywhere now.
void CameraWall::ShowFreeView(int screen, double now)
{
	int freeViews[CameraFile::kViews];
	int count = 0;
	for (int view = 0; view < CameraFile::kViews; ++view)
		if (!IsOnVisibleScreen(view))
			freeViews[count++] = view;
	if (count)
		Show(freeViews[RandomIndex(count)], screen, now);
}

bool CameraWall::IsOnVisibleScreen(int view) const
{
	return std::any_of(std::begin(kVisibleScreens), std::end(kVisibleScreens),
	                   [&](int screen) { return screens_[screen].view == view; });
}

void CameraWall::Show(int view, int screen, double now)
{
	Screen& changing = screens_[screen];
	if (changing.view == view)
		return;
	changing.viewBefore = changing.view;
	changing.view = view;
	changing.switchedAt = now;
	changing.turnStart = RandomBetween(0, 1);
	changing.turnSeconds = RandomBetween(18, 30);
}

// Any screen but the large one that nobody sees.
void CameraWall::LoseSignal(double now)
{
	Screen& screen = screens_[1 + RandomIndex(kCameraScreens - 1)];
	screen.lostAt = now;
	screen.lostSeconds = RandomBetween(0.3, 1.4);
}

CameraShot CameraWall::ShotOf(int which, double now) const
{
	const Screen& screen = screens_[which];
	const double sinceSwitch = now - screen.switchedAt;
	const bool isLost = now - screen.lostAt < screen.lostSeconds;
	CameraShot shot;
	shot.view = sinceSwitch < kSnowAfter ? screen.viewBefore : screen.view;
	shot.isSnow = isLost || (sinceSwitch >= kSnowAfter && sinceSwitch < kSnowUntil);
	if (sinceSwitch < kSnowAfter)
		shot.unsettled = kOldPictureUnsettled;
	else if (sinceSwitch >= kSnowUntil && sinceSwitch < kSettledAfter)
		shot.unsettled = (kSettledAfter - sinceSwitch) / (kSettledAfter - kSnowUntil);
	shot.left = kStartInMiddle;
	shot.top = kStartInMiddle;
	if (settings_.pans)
	{
		const double turned = kBeyondTheEnds * sin(2 * face::kPi * (now / screen.turnSeconds + screen.turnStart));
		shot.left += kFarthestAside * std::clamp(turned, -1.0, 1.0);
		shot.top += kSway * sin(now / kSwaySpeed + screen.seed);
	}
	shot.noise = settings_.noise;
	shot.seconds = now;
	shot.seed = screen.seed;
	return shot;
}

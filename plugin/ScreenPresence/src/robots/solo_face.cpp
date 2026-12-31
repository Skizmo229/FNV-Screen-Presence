// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See solo_face.h.
#include "solo_face.h"

#include "../effects/picture_rolls.h"
#include "../engine/actors.h"
#include "../engine/menus.h"
#include "../engine/player_view.h"
#include "../glass/glass_shape.h"
#include "../settings/config.h"
#include "../util/clock.h"
#include "../util/log.h"
#include "face_changes.h"
#include "nearest_robot.h"
#include "robot_limits.h"

#include <algorithm>
#include <iterator>

namespace
{
	constexpr float kBeginsNear = 3500;     // once it is drawn it stays so up to kFarthestFace: no to and fro
	constexpr double kLookSeconds = 0.5;
	constexpr double kApplySeconds = 0.1;   // the game may have loaded its picture again
	constexpr int kMostVoices = 8;
}

SoloFace::SoloFace(const SoloFaceInfo& info) : info_(info), voiceReader_(info.voiceFolder)
{
	face_.Screen().SetFile(info_.picture);
	face_.Screen().SetName(info_.name);
}

void SoloFace::Frame()
{
	wrongFaces_.Clean();
	if (!*info_.isOn || hasFailed_)
	{
		Leave("switched off");  // in the menu, a moment ago
		return;
	}
	const double now = NowSeconds();
	const engine::Nearest nearest = FindNearest(now);
	const bool isNear = nearest.IsHere() && nearest.distance < (face_.IsOpen() ? kFarthestFace : kBeginsNear);
	if (isNear)
		nearAt_ = now;
	if (!face_.IsOpen())
	{
		if (isNear && now >= lookAt_)
			Arrive(nearest.distance, now);
		return;
	}
	if (now - nearAt_ > kKeptAfterLeavingSeconds)
	{
		Leave("gone");
		return;
	}
	if (!IsReady())
		return;
	Act(nearest.id, isNear, now);
	if (isNear && !info_.isBigScreen)
		g_nearestRobot.Offer(nearest.id, nearest.distance);
	SeeGlass(nearest.id, now);
	ShowPicture(now);
}

void SoloFace::Changed(const wchar_t* setting)
{
	const wchar_t* glassSetting = info_.isBigScreen ? L"BigScreenGlass" : L"CrtGlass";
	const wchar_t* lineSetting = info_.isBigScreen ? L"BigScreenScanLines" : L"ScanLines";
	const wchar_t* const drawnSettings[] = {info_.brightnessSetting, glassSetting, lineSetting};
	const bool isDrawn = std::any_of(std::begin(drawnSettings), std::end(drawnSettings),
	                                 [setting](const wchar_t* drawn) { return !_wcsicmp(setting, drawn); });
	if (!isDrawn && ScreenColourOf(*info_.colour) == look_.colour)
		return;
	Leave("how it looks was changed");
	lookAt_ = 0;
}

void SoloFace::Leave(const char* why)
{
	if (!face_.IsOpen())
		return;
	ScreenTexture& screen = face_.Screen();
	Log("%s: %s; %d drawings, %.1f ms each, upload %.2f ms", info_.name, why, screen.Uploads(), face_.MsPerDrawing(),
	    screen.AverageUploadMs());
	wrongFaces_.Leave();
	face_.Close();
	screen.ResetCounters();
}

// The nearest of those who have this face.
engine::Nearest SoloFace::FindNearest(double now)
{
	const engine::Nearest nearest = engine::NearestOf(info_.ids);
	if (!info_.isAlsoAtDam)
		return nearest;
	if (now >= damLookAt_)
	{
		damLookAt_ = now + kLookSeconds;
		damScreen_ = engine::NearestDamScreen(engine::kPart_DamYesMan);
	}
	const bool isDamNearer = damScreen_.IsHere() && (!nearest.IsHere() || damScreen_.distance < nearest.distance);
	return isDamNearer ? damScreen_ : nearest;
}

// It has come near: the face is loaded, if the game shows its picture, or Victor's instead.
void SoloFace::Arrive(float distance, double now)
{
	lookAt_ = now + kLookSeconds;
	if (!face_.Screen().IsLoaded() && !(info_.isKept && WrongFaces::AreOn(info_.ids)))
		return;
	const int brightnessPercent = ReadBrightnessPercent(info_.brightnessSetting);
	Log("%s: here, %.0f units away; brightness %d", info_.name, distance, brightnessPercent);
	look_ = {brightnessPercent / 100.0, ScreenColourOf(*info_.colour)};
	face_.Open(BesidePlugin(info_.faceFile), look_,
	           info_.isBigScreen ? LiveFace::Target::kBigScreen : LiveFace::Target::kRobot);
	face_.BeginAnew();
	senses_ = RobotSenses{};
	alert_ = RedAlert{};
	isNew_ = true;
}

// Whether the face can be drawn. Until then the game's own picture stays.
bool SoloFace::IsReady()
{
	if (!face_.HasFailed())
		return face_.IsReady();
	Log("%s: can't use %s; the game's own picture stays", info_.name, Narrow(info_.faceFile).c_str());
	Leave("failed");
	hasFailed_ = true;
	return false;
}

// What it says and does in this frame.
void SoloFace::Act(uint32_t id, bool isNear, double now)
{
	engine::Voice voices[kMostVoices];
	const int count = voiceReader_.Read(voices, kMostVoices);
	const double faceTime = face_.Listen({voices, count, engine::GamePaused()}, info_.name);
	TurnRed(now);
	isNew_ = false;
	if (isNear && IsSenseDue(id, now))
	{
		senseAt_ = now + face::kStepSeconds;
		Sense(id, now);
	}
	face_.Act(faceTime);
}

// Whether it is time to see what happens to it. A hit doesn't wait for the next step.
bool SoloFace::IsSenseDue(uint32_t id, double now) const
{
	return now >= senseAt_ || (!info_.isBigScreen && senses_.WasStruck(id, engine::FormById(id)));
}

void SoloFace::TurnRed(double now)
{
	face::FaceActing& acting = face_.Acting();
	const engine::ActorState state = info_.isBigScreen ? engine::ActorState::kCalm : engine::StateOf(info_.ids);
	const bool toRed = alert_.IsCalledFor(state, acting.IsAlerted(), now);
	if (toRed != acting.IsAlerted())
		Log("%s: %s", info_.name, ColourNews(toRed, isNew_));
	acting.Alert(toRed, isNew_ || !g_config.redAlertTear);
}

// What happens to the robot: where it looks, what hits it, and when its screen goes off.
void SoloFace::Sense(uint32_t id, double now)
{
	face::FaceActing& acting = face_.Acting();
	const bool isKnown = senses_.Knows(id);
	const RobotSenses::News news =
		senses_.Look({id, engine::FormById(id), info_.name, acting.IsAlerted(), info_.isBigScreen}, now);
	acting.situation.gaze = senses_.Gaze();
	if (info_.isBigScreen)
		return;
	acting.situation.isSuspicious = senses_.IsSuspicious();
	acting.situation.isDying = senses_.IsDown();
	if (news.hitWay)
		acting.Hit(news.hitWay, news.isHardHit);
	if (news.slip.strength > 0)
		acting.Slip(news.slip.strength, news.slip.seconds);
	acting.SwitchScreen(senses_.IsScreenOn(face_.IsTalking(), now), !isKnown);
	if (face_.Screen().HasPicture())
		g_faceChanges.NewFaceIsReady(id);
	if (g_faceChanges.TakeReturn(id))
	{
		const PictureSlip slip = AsSettingsSay(kSlipAfterFaceChange);
		acting.Slip(slip.strength, slip.seconds);
	}
}

// The curved glass follows the player, on the big screens and on the nearest robot, and the picture rolls behind it. A
// flat one can break as well.
void SoloFace::SeeGlass(uint32_t id, double now)
{
	crt_glass::View view;
	if (crt_glass::LookOf(info_.isBigScreen ? crt_glass::kBigScreen : crt_glass::kRobotScreen).ChangesPicture())
	{
		if (!info_.isBigScreen)
			view = g_nearestRobot.ViewOf(id, engine::FormById(id));
		else if (g_config.glassFollows &&
		         !engine::GlassAngles(engine::FormById(id), true, view.fromRight, view.fromAbove))
			view = {};  // seen from the front
		g_pictureRolls.RollInDrawing(id, NowSeconds(), view);
	}
	if (!info_.isBigScreen && senses_.Knows(id))
		view.cracks = senses_.Cracks();
	face_.SeeFrom(view, now);
}

void SoloFace::ShowPicture(double now)
{
	if (face_.TakePicture())
		applyAt_ = 0;  // at once
	if (!face_.Screen().HasPicture())
		return;
	if (info_.isKept)
		wrongFaces_.Cover(info_.ids, {face_.Screen().Texture(), info_.name}, now);
	if (now < applyAt_)
		return;
	applyAt_ = now + kApplySeconds;
	face_.Screen().Apply();
}

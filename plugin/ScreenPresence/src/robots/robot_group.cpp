// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See robot_group.h.
#include "robot_group.h"

#include "../effects/picture_rolls.h"
#include "../engine/menus.h"
#include "../engine/textures.h"
#include "../glass/glass_shape.h"
#include "../settings/config.h"
#include "../util/clock.h"
#include "../util/log.h"
#include "../util/random.h"
#include "cracked_screens.h"
#include "face_changes.h"
#include "nearest_robot.h"
#include "pulse_scramble.h"

#include <algorithm>
#include <iterator>

namespace
{
	constexpr double kLookSeconds = 0.25;
	constexpr double kLookSecondsWhileTurning = 0.05;  // or those that turn red one after the other would do it at once
	constexpr double kNearestSeconds = 0.5;
	constexpr double kDarkKeepsPlaceSeconds = 0.5;     // a dying robot stays live, from one step to the next
	constexpr int kMostVoices = 16;
	constexpr int kDarkGlass = face::kOffSteps - 1;
	constexpr float kCracksSeenFrom = 2500;            // further away they would be thinner than a point

	// The settings that are a part of the finished drawings, besides the brightness and the colour.
	constexpr const wchar_t* kDrawnSettings[] = {
		L"CrtGlass", L"ScanLines", L"Smoke", L"BrokenGlitches", L"ScreenGlitchStrength", L"ScreenEffects"};

	bool IsSame(const wchar_t* setting, const wchar_t* other)
	{
		return !_wcsicmp(setting, other);
	}

	// The voices of one robot among those of a frame.
	int VoicesOf(uint32_t robot, const face::VoicesNow& voices, engine::Voice (&own)[kMostVoices])
	{
		int count = 0;
		for (int i = 0; i < voices.count; ++i)
			if (voices.voices[i].speaker == robot)
				own[count++] = voices.voices[i];
		return count;
	}
}

void RobotGroup::Frame()
{
	if (!*info_.isOn || hasFailed_)
	{
		Leave("switched off");  // in the menu, a moment ago
		return;
	}
	const double now = NowSeconds();
	if (now >= lookAt_ || g_faceChanges.IsFaceDue())
		LookAround(now);
	if (robots_.empty())
	{
		if (isAwake_ && now - seenAt_ > kKeptAfterLeavingSeconds)
			Leave("gone");
		return;
	}
	seenAt_ = now;
	for (const GroupedRobot& robot : robots_)
		if (robot.copy && !robot.isLive)
			g_crackedScreens.Keep(robot.id, CrackedScreens::Use::kFace);
	Faceless().MakeNext();
	if (!isAwake_ && !NearestAwake(robots_))  // dead ones only need dark glass
	{
		for (GroupedRobot& robot : robots_)
			Step(robot, now);
		Show(now);
		return;
	}
	if (!isAwake_)
		Wake();
	if (!IsReady())
		return;
	Animate(now);
	Show(now);
}

// What the robots say and do in this frame.
void RobotGroup::Animate(double now)
{
	engine::Voice voices[kMostVoices];
	const int voiceCount = voiceReader_.Read(voices, kMostVoices);
	if (voiceCount >= 0)
		GivePlacesToSpeakers(voices, voiceCount, now);
	if (now >= nearestAt_)
	{
		nearestAt_ = now + kNearestSeconds;
		places_.KeepNearest(robots_, now);
	}
	if (const GroupedRobot* nearest = NearestAwake(robots_))
		g_nearestRobot.Offer(nearest->id, nearest->distance);
	for (GroupedRobot& robot : robots_)
	{
		Step(robot, now);
		robot.siren.Chirp(info_.name, robot.id, robot.ref, robot.isDown, now);
	}
	for (LivePlace& place : places_)
		if (place.robot)
			DrawLive(place, {voices, voiceCount, engine::GamePaused()}, now);
	if (drawings_.KeepNeeded(robots_, now))
		smoke_.ForgetDrawings();
	places_.CloseUnused(now);
}

void RobotGroup::Changed(const wchar_t* setting)
{
	const bool isDrawn = std::any_of(std::begin(kDrawnSettings), std::end(kDrawnSettings),
	                                 [setting](const wchar_t* drawn) { return IsSame(setting, drawn); });
	const bool isRecoloured = isAwake_ && ScreenColourOf(*info_.colour) != look_.colour;
	if (!isDrawn && !IsSame(setting, info_.brightnessSetting) && !isRecoloured)
		return;
	Leave("how it's drawn was changed");
	lookAt_ = 0;
}

void RobotGroup::Leave(const char* why)
{
	if (!isAwake_ && robots_.empty())
		return;
	Log("%s: %s; %d live drawings, %.1f ms each", info_.name, why, places_.DrawingsShown(), places_.MsPerDrawing());
	for (GroupedRobot& robot : robots_)
		Forget(robot);
	robots_.clear();
	copies_.Clean();
	places_.Close();
	drawings_.Free();
	smoke_.Free();
	isAwake_ = false;
}

// ---------------------------------------------------------------- who is here

void RobotGroup::LookAround(double now)
{
	const bool someTurn = std::any_of(robots_.begin(), robots_.end(),
	                                  [](const GroupedRobot& robot) { return robot.colour.IsPlanned(); });
	lookAt_ = now + (someTurn ? kLookSecondsWhileTurning : kLookSeconds);
	FoundRobot found[kMostRobots];
	const int count = FindRobots(info_.pictures, copies_, found, kMostRobots);
	if (count < 0)
		return;
	for (GroupedRobot& robot : robots_)
		robot.isFound = false;
	const size_t before = robots_.size();
	for (int i = 0; i < count; ++i)
	{
		GroupedRobot& robot = Meet(found[i], now);
		NoticeState(robot, found[i], now);
		KeepPicture(robot, found[i].screen, now);
	}
	ForgetGone();
	copies_.Clean();
	smoke_.Share(robots_);
	if (robots_.size() != before)
		Log("%s: %zu around", info_.name, robots_.size());
}

// The robot that has been found, whether it was here already or not.
GroupedRobot& RobotGroup::Meet(const FoundRobot& found, double now)
{
	GroupedRobot* robot = RobotWith(robots_, found.id);
	if (!robot)
	{
		robots_.emplace_back();
		robot = &robots_.back();
		robot->id = found.id;
		robot->acting.Begin(now);
		robot->stepsAt = now + RandomBetween(0, face::kStepSeconds);  // not all in the same beat
		robot->smokeAhead = smoke_.NextAhead();
	}
	robot->isFound = true;
	robot->ref = found.ref;
	robot->distance = found.distance;
	robot->isDown = found.state == engine::ActorState::kDown;
	return *robot;
}

// Whether it fights or something has alerted it: its siren, and the colour of its screen.
void RobotGroup::NoticeState(GroupedRobot& robot, const FoundRobot& found, double now)
{
	const engine::ActorState state = found.hasAlertPicture ? engine::ActorState::kFighting : found.state;
	const bool canChirp = info_.hasSiren && !robot.isNew && !robot.isDown;
	robot.siren.Notice(state == engine::ActorState::kFighting, found.isAlerted, canChirp, now);
	const bool toRed = robot.alert.IsCalledFor(state, robot.colour.IsRed(), now);
	if (robot.colour.Follow(toRed, robot.isNew, drawings_.IsRedReady(), now, lastBeat_))
		Log("%s: %08X %s", info_.name, robot.id, ColourNews(toRed, robot.isNew));
}

void RobotGroup::ForgetGone()
{
	for (size_t i = robots_.size(); i-- > 0;)
	{
		if (robots_[i].isFound)
			continue;
		Forget(robots_[i]);
		robots_.erase(robots_.begin() + i);
	}
}

// It is gone, or nobody draws it any more: it gets the game's picture back, if it is still there, and gives up what was
// lent to it. That can happen in the middle of a line.
void RobotGroup::Forget(GroupedRobot& robot)
{
	places_.TakeFrom(robot.id);
	if (robot.copy)
		robot.copy->TakeOff(robot.id, robot.ref);
	robot.copy = nullptr;
	GroupSmoke::GiveBack(robot);
}

// ---------------------------------------------------------------- its own texture

// Sees to it that its screen has a texture of its own, also when the game has loaded the robot again.
void RobotGroup::KeepPicture(GroupedRobot& robot, void* screen, double now)
{
	const bool hasDrawings = isAwake_ && drawings_.AreReady();
	const bool hasDarkGlass = robot.isDown && g_config.deathScreen && Faceless().AreReady();
	if (!hasDrawings && !hasDarkGlass)
		return;
	if (hasDrawings)
		g_faceChanges.NewFaceIsReady(robot.id);
	if (g_faceChanges.IsChanging(robot.id) || g_pulseScramble.Covers(robot.id))
		return;  // its face comes when the snow is over
	if (g_faceChanges.TakeReturn(robot.id))
		SlipPicture(robot, AsSettingsSay(kSlipAfterFaceChange), now);
	engine::TextureCopy* copy = copies_.Find(engine::TextureOn(screen));
	if (!copy)
		GiveCopy(robot, screen);
	else if (copy != robot.copy)  // it was out of reach for a while, and still has it
	{
		LoseCopy(robot);
		robot.copy = copy;
		copy->UseAgain();
	}
}

void RobotGroup::GiveCopy(GroupedRobot& robot, void* screen)
{
	LoseCopy(robot);
	robot.copy = &copies_.TakeFree();
	robot.copy->PutOn(screen);
	if (robot.isDown && g_config.deathScreen && robot.isNew)
		robot.offStep = kDarkGlass;
	// something has to be on it before the next frame; Show will choose
	if (robot.offStep >= face::kFacelessStep)
		robot.copy->SetPicture(Faceless().Off(robot.offStep));
	else if (isAwake_ && drawings_.AreReady())
		robot.copy->SetPicture(drawings_.UsualTexture());
	else
		robot.copy->SetPicture(Faceless().Off(kDarkGlass));
}

// The robot doesn't use this copy any more. If a screen still has it, that shows the game's own picture from now on.
void RobotGroup::LoseCopy(GroupedRobot& robot)
{
	if (robot.copy)
		robot.copy->ShowOriginal();
	robot.copy = nullptr;
}

// ---------------------------------------------------------------- what they do

// The first robot that isn't dead has come near: the drawings are made.
void RobotGroup::Wake()
{
	const int brightnessPercent = ReadBrightnessPercent(info_.brightnessSetting);
	look_ = {brightnessPercent / 100.0, ScreenColourOf(*info_.colour)};
	const std::wstring faceFile = BesidePlugin(info_.faceFile);
	Log("%s: %zu here, the nearest %.0f units away; brightness %d", info_.name, robots_.size(),
	    NearestAwake(robots_)->distance, brightnessPercent);
	places_.Open(faceFile, look_, info_.name, *info_.manners);
	drawings_.Start(faceFile, look_, *info_.manners);
	if (info_.smokes && g_config.smoke)
		smoke_.Start(faceFile, look_, UsualPose(*info_.manners));
	voiceReader_.Reset();
	speakers_.Reset();
	isAwake_ = true;
}

// Whether the face and the calm drawings are there. Until then the robots keep the game's picture.
bool RobotGroup::IsReady()
{
	const LiveFace& face = places_.FirstFace();
	if (face.HasFailed())
	{
		Log("%s: can't use %s; the game's own picture stays", info_.name, Narrow(info_.faceFile).c_str());
		Leave("failed");
		hasFailed_ = true;
		return false;
	}
	if (face.IsLoading())
		return false;
	drawings_.MakeTextures();
	return drawings_.AreReady();
}

void RobotGroup::GivePlacesToSpeakers(engine::Voice* voices, int count, double now)
{
	for (const NewLine& line : speakers_.Find(places_.FirstFace().Face(), robots_, voices, count))
	{
		const GroupedRobot* robot = RobotWith(robots_, line.robot);
		const bool isHeard = places_.GiveToSpeaker(*robot, now) != nullptr;
		Log("%s: %s comes from %08X%s", info_.name, line.voiceFile, line.robot,
		    isHeard ? "" : "; too many talk at once");
	}
}

// One step of a robot, 12.5 times a second as cartoons do: what happens to it, and what it does if it isn't drawn live.
void RobotGroup::Step(GroupedRobot& robot, double now)
{
	robot.isNew = false;
	if (robot.senses.WasStruck(robot.id, robot.ref))
		robot.stepsAt = now;  // that doesn't wait for its next turn
	if (now < robot.stepsAt)
		return;
	robot.stepsAt = (std::max)(robot.stepsAt + face::kStepSeconds, now);
	LivePlace* place = places_.Of(robot.id);
	Feel(robot, place, now);
	SwitchScreen(robot, place, now);
	robot.colour.Step(robot.isLive, drawings_.IsRedReady(), now);
	robot.acting.Step({robot.senses.Gaze(), robot.isDown, info_.manners->broken}, now);
}

// What it notices goes to whoever draws it.
void RobotGroup::Feel(GroupedRobot& robot, LivePlace* place, double now)
{
	const RobotSenses::News news = robot.senses.Look({robot.id, robot.ref, info_.name, robot.colour.IsRed()}, now);
	robot.isDown = robot.senses.IsDown();
	if (news.slip.strength > 0)
		SlipPicture(robot, news.slip, now);
	if (news.hitWay)
		robot.acting.Hit(news.isHardHit);
	if (!place)
		return;
	if (news.hitWay)
		place->face.Acting().Hit(news.hitWay, news.isHardHit);
	place->face.Acting().situation = {robot.senses.Gaze(), robot.senses.IsSuspicious(), robot.isDown};
}

// Its screen goes off when it dies, after its last words, and on again when it is alive again. One that is drawn live
// keeps its place until its screen has gone off: the finished drawings would begin with that anew.
void RobotGroup::SwitchScreen(GroupedRobot& robot, LivePlace* place, double now)
{
	const bool isOn = robot.senses.IsScreenOn(place && place->face.IsTalking(), now);
	if (!place)
	{
		if (!isOn)
			robot.offStep = (std::min)(robot.offStep + 1, kDarkGlass);
		else if (robot.offStep != GroupedRobot::kScreenOn)
			--robot.offStep;
		return;
	}
	face::FaceActing& acting = place->face.Acting();
	acting.SwitchScreen(isOn);
	if (robot.isDown)
		place->keptUntil = now + kDarkKeepsPlaceSeconds;
	if (isOn || acting.IsScreenSwitching())
		return;
	place->robot = 0;
	robot.offStep = kDarkGlass;
}

void RobotGroup::SlipPicture(GroupedRobot& robot, const PictureSlip& slip, double now)
{
	robot.acting.Slip(slip.seconds, now);
	if (LivePlace* place = places_.Of(robot.id))
		place->face.Acting().Slip(slip.strength, slip.seconds);
}

// One frame of a robot that is drawn live.
void RobotGroup::DrawLive(LivePlace& place, const face::VoicesNow& voices, double now)
{
	LiveFace& face = place.face;
	if (!face.IsReady())
		return;
	GroupedRobot* robot = RobotWith(robots_, place.robot);
	if (!robot)
	{
		place.robot = 0;
		return;
	}
	engine::Voice own[kMostVoices];
	const int count = voices.count < 0 ? voices.count : VoicesOf(robot->id, voices, own);
	const double faceTime = face.Listen({own, count, voices.isGamePaused}, info_.name);
	if (face.IsTalking())
		place.usedAt = now;
	face.Acting().Alert(robot->colour.IsRed(), !g_config.redAlertTear);
	if (!place.isSmokeAligned)
		place.smokeAhead = now + robot->smokeAhead - faceTime;
	else  // the time of the face stands still in a pause
		robot->smokeAhead = faceTime + place.smokeAhead - now;
	place.isSmokeAligned = true;
	face.Act(faceTime, place.smokeAhead);
	crt_glass::View view;
	if (crt_glass::LookOf(crt_glass::kRobotScreen).ChangesPicture())
	{
		view = g_nearestRobot.ViewOf(robot->id, robot->ref);
		if (place.isDrawn)
			g_pictureRolls.RollInDrawing(robot->id, NowSeconds(), view);
	}
	view.cracks = robot->senses.Cracks();
	face.SeeFrom(view, now);
	if (face.TakePicture())
		place.isDrawn = true;
}

// ---------------------------------------------------------------- what they show

void RobotGroup::Show(double now)
{
	smoke_.BeginFrame();
	if (smoke_.IsReady())
		drawings_.LayStillSmoke(smoke_.Loop());
	for (GroupedRobot& robot : robots_)
	{
		if (!robot.copy)
			continue;
		if (IDirect3DTexture9* picture = PictureOf(robot, now))
			robot.copy->SetPicture(picture);
	}
}

// Null: the picture stays as it is.
IDirect3DTexture9* RobotGroup::PictureOf(GroupedRobot& robot, double now)
{
	LivePlace* place = places_.Of(robot.id);
	robot.isLive = place && place->isDrawn;
	const auto withCracks = [&robot, now](IDirect3DTexture9* picture, bool moves) {
		const bool isNear = robot.distance < kCracksSeenFrom;
		return isNear ? g_crackedScreens.Show(robot.id, CrackedScreens::Use::kFace, picture, moves, now) : picture;
	};
	if (!robot.isLive && robot.offStep >= face::kFacelessStep)
		return withCracks(Faceless().Off(robot.offStep), !Faceless().AreReady());  // or it is being made anew
	if (!isAwake_ || !drawings_.AreReady())
		return nullptr;
	if (robot.isLive)
		return place->face.Screen().Texture();
	const ChosenDrawing chosen = drawings_.Choose(robot);
	if (IDirect3DTexture9* withSmoke = smoke_.Show(robot, chosen, now))
		return withCracks(withSmoke, true);
	return withCracks(chosen.drawings->Texture(chosen.number), false);
}

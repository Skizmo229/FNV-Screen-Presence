// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See group_scene.h.
#include "group_scene.h"

#include "faces/face_limits.h"
#include "shared/texture_number.h"
#include "test_settings.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
	using namespace made_up_game;

	constexpr uint32_t kFirstId = 0x112650;  // any that belong to no robot the plugin knows by its id
	constexpr float kFirstEast = 200;
	constexpr float kApart = 150;
	constexpr int kWithoutProcess = 5;       // this robot is so far away for the game that nothing is worked out for it

	constexpr double kDegrees = 57.29578;    // in a radian
	constexpr float kGlassInFront = 33;      // the middle of a robot's glass is so far in front of its feet

	// The heads move so little that a mouth is never further away than this.
	constexpr Shift kHeadMoves = {3, 3, 6, 6};

	constexpr int kFilmedSize = 256;         // of each of the six pictures in the film
	constexpr double kFilmRate = 25;

	int LevelsOf(IDirect3DTexture9* texture)
	{
		return static_cast<int>(texture->GetLevelCount());
	}
	constexpr int kLiveLevels = face::kPictureLevels;
	constexpr int kSharedLevels = kLiveLevels - 1;
	constexpr int kMomentaryLevels = kLiveLevels - 2;
}

GroupScene::GroupScene(const RobotKind& itsKind, const Voices& itsVoices) :
	kind(itsKind), voices(itsVoices), picture(graphics, itsKind.picture), otherPicture(graphics, itsKind.otherPicture),
	mouth_(itsKind.mouth, itsKind.mouthChannel, kHeadMoves, 2),
	film_("film.mp4", 3 * kFilmedSize, 2 * kFilmedSize, kFilmRate, FilmLook::kAsInTheGame)
{
	SetUpRobots();
	ReadSettingsWithoutGlass();
	g_config.*kind.areOthersOn = false;
	g_config.screenGlitches = false;  // a slipping picture could be taken for an open mouth
	frames.afterFrame = [this] { LookAtAll(); };
}

void GroupScene::SetUpRobots()
{
	std::vector<GameObject*> nearOnes;
	std::vector<GameObject*> others;
	for (int i = 0; i <= kStranger; ++i)
	{
		Robot& robot = robots.emplace_back(kFirstId + i, game.room, i == kStranger ? &otherPicture : &picture);
		robot.MoveTo(kFirstEast + i * kApart);
		game.Add(robot.actor);
		(i < kRobots - 2 ? nearOnes : others).push_back(&robot.actor);
	}
	robots[kWithoutProcess].actor.RemoveProcess();
	game.actors.Set(nearOnes, others);
}

void GroupScene::StandInFrontOfFirst(double degreesToItsRight, float distance)
{
	const double angle = degreesToItsRight / kDegrees;
	game.player.MoveTo(static_cast<float>(kFirstEast + distance * sin(angle)),
	                   static_cast<float>(kGlassInFront + distance * cos(angle)));
}

void GroupScene::Run(double seconds)
{
	mostOpen.fill(0);
	frames.Run(seconds);
}

void GroupScene::ForgetChanges()
{
	changes.fill(0);
	mostChangesAtOnce = 0;
}

void GroupScene::LookAtAll()
{
	CountChanges();
	if (frameCount_++ % 2 == 0)
		ReadMouths();
}

void GroupScene::CountChanges()
{
	int now = 0;
	for (int i = 0; i < kRobots; ++i)
	{
		const uint64_t mark = MarkOf(i);
		if (mark == marks_[i])
			continue;
		marks_[i] = mark;
		++changes[i];
		++now;
	}
	mostChangesAtOnce = (std::max)(mostChangesAtOnce, now);
}

void GroupScene::ReadMouths()
{
	for (int i = 0; i < kFilmed; ++i)
	{
		if (LookAt(i))
			mostOpen[i] = (std::max)(mostOpen[i], mouth_.Opening(seen));
		Paste(seen, filmed_, i % 3 * kFilmedSize, i / 3 * kFilmedSize, kSeenSize / kFilmedSize);
	}
	film_.Add(filmed_);
}

// A number for the picture that a robot shows: another one when that changes. A robot with smoke has a texture of its
// own, in which the smoke changes all the time: there it is made from the eyes.
uint64_t GroupScene::MarkOf(int robot) const
{
	constexpr RECT kEyes = {280, 236, 370, 262};
	IDirect3DTexture9* shown = Shown(robot);
	uint64_t mark = NumberOf(shown);
	D3DLOCKED_RECT locked;
	if (!kind.smokes || !HasFinishedDrawing(robot) || FAILED(shown->LockRect(0, &locked, &kEyes, D3DLOCK_READONLY)))
		return mark;
	for (int y = 0; y < kEyes.bottom - kEyes.top; y += 2)
	{
		const uint8_t* row = static_cast<const uint8_t*>(locked.pBits) + static_cast<size_t>(y) * locked.Pitch;
		for (int x = 0; x < kEyes.right - kEyes.left; x += 2)
			mark = mark * 31 + reinterpret_cast<const uint32_t*>(row)[x];
	}
	shown->UnlockRect(0);
	return mark;
}

bool GroupScene::LookAt(int robot)
{
	Picture now;
	if (!ReadTexture(Shown(robot), IsDrawnLive(robot) ? 1 : 0, now))
		return false;
	seen = HasMomentaryDrawing(robot) ? Doubled(now) : now;
	return true;
}

double GroupScene::RednessOf(int robot)
{
	return LookAt(robot) ? Redness(seen) : 0;
}

double GroupScene::BrightnessOf(int robot)
{
	return LookAt(robot) ? MeanBrightness(seen, kGreen) : -1;
}

void GroupScene::RememberWaiting(int robot, bool red)
{
	LookAt(robot);
	std::vector<Picture> waiting = {seen};
	if (kind.waitsWithOtherMouths)
	{
		// with a smile or without, or with the grin of his own picture, or on the way from one to the other
		FaceArtist artist(kind.faceFile);
		waiting.clear();
		for (int mouth : {0, face::kGrim, artist.Manners().dreaming.mouth, static_cast<int>(face::kMouthHalf),
		                  face::kMouthHalf + face::kGrim})
		{
			face::Pose pose;
			pose.expression.mouth = mouth;
			pose.picture.red = red;
			waiting.push_back(artist.Draw(pose));
		}
	}
	mouth_.SetWaitingPictures(std::move(waiting));
}

bool GroupScene::AllShowGamePicture() const
{
	for (int i = 0; i < kRobots; ++i)
	{
		if (!ShowsGamePicture(i))
			return false;
	}
	return true;
}

bool GroupScene::IsDrawnLive(int robot) const
{
	return LevelsOf(Shown(robot)) == kLiveLevels;
}

bool GroupScene::HasFinishedDrawing(int robot) const
{
	return LevelsOf(Shown(robot)) == kSharedLevels;
}

bool GroupScene::HasMomentaryDrawing(int robot) const
{
	return LevelsOf(Shown(robot)) == kMomentaryLevels;
}

PlayingSound* GroupScene::Say(const std::string& line, int robot, VoiceState state)
{
	PlayingSound* voice = game.audio.Start(VoicePath(kind.voiceFolder, line), state);
	if (robot != kNobody)
		game.audio.SetSource(*voice, robots[robot].bone);
	return voice;
}

void GroupScene::SetFighting(std::initializer_list<int> which, bool fights)
{
	for (int robot : which)
		robots[robot].actor.SetFighting(fights);
}

void GroupScene::SetAlerted(std::initializer_list<int> which, bool isAlerted)
{
	for (int robot : which)
		robots[robot].actor.SetAlerted(isAlerted);
}

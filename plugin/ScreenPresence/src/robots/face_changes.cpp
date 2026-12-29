// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See face_changes.h.
#include "face_changes.h"

#include "../effects/sound_effects.h"
#include "../engine/actors.h"
#include "../engine/memory.h"
#include "../engine/references.h"
#include "../engine/scene.h"
#include "../engine/textures.h"
#include "../settings/config.h"
#include "../util/log.h"
#include "faceless_pictures.h"
#include "robot_limits.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <iterator>

// never destroyed: the game may still show its copies while it exits
FaceChanges& g_faceChanges = *new FaceChanges;

namespace
{
	constexpr double kWatchSeconds = 0.03;     // the change has to be noticed before the new picture has been looked at
	constexpr float kNear = 3000;              // nobody sees it from further away
	constexpr double kForgetSeconds = 5;       // a robot that is out of sight for so long begins anew
	constexpr double kSettledSeconds = 1;      // a robot has other faces for a moment while its place is loaded
	constexpr double kVictorSeconds = 0.7;     // so long it snows at least when he turns up
	constexpr double kReadyEarlySeconds = 0.1;  // with a new face that is ready it may end so much before the setting
	constexpr double kPatienceSeconds = 2;     // and without one so much after it
	constexpr double kReturnSeconds = 1;       // whoever hasn't asked by then isn't interested
	constexpr int kMostCrackles = 2;           // in one frame: ten robots at once would be a noise
	constexpr double kWholeShowSeconds = 2;    // it goes off and on in this time; faster if less is set

	constexpr char kFaceFolder[] = "\\securitron";
	constexpr size_t kFaceFolderLength = sizeof(kFaceFolder) - 1;
	constexpr char kBlankFace[] = "blank";     // a screen without a face
	constexpr char kVictorsFace[] = "victor";

	// Whose screens may have another colour.
	struct ColouredFace
	{
		const char* name;
		bool Config::*isDrawn;
		ColourChoice Config::*colour;
	};
	constexpr ColouredFace kColouredFaces[] = {
		{kVictorsFace, &Config::victor, &Config::victorColour},
		{"jane", &Config::jane, &Config::janeColour},
		{"marilyn", &Config::marilyn, &Config::marilynColour},
		{"police", &Config::police, &Config::policeColour},
		{"infantry", &Config::army, &Config::armyColour},
		{"yesman", &Config::yesMan, &Config::yesManColour},
	};

	// A face that isn't drawn has the game's own picture, with the usual colour.
	const ColourChoice& ColourOf(const char* faceName)
	{
		static const ColourChoice kNoChoice;
		for (const ColouredFace& face : kColouredFaces)
			if (!strcmp(faceName, face.name) && g_config.*face.isDrawn)
				return g_config.*face.colour;
		return kNoChoice;
	}
}

void FaceChanges::Frame(double now)
{
	copies_.Clean();
	if (!g_config.reboot)
	{
		if (isSwitchedOn_)
			Leave();
		isSwitchedOn_ = false;
		return;
	}
	isSwitchedOn_ = true;
	cracklesInFrame_ = 0;
	if (now >= watchAt_)
	{
		watchAt_ = now + kWatchSeconds;
		Watch(now);
	}
	for (size_t i = changes_.size(); i-- > 0;)
		if (!Continue(changes_[i], now))
			changes_.erase(changes_.begin() + i);
	const auto isOld = [now](const Return& it) { return now - it.at > kReturnSeconds; };
	returns_.erase(std::remove_if(returns_.begin(), returns_.end(), isOld), returns_.end());
}

bool FaceChanges::IsChanging(uint32_t robot) const
{
	const auto isIt = [robot](const Change& change) { return change.robot == robot; };
	return std::any_of(changes_.begin(), changes_.end(), isIt);
}

void FaceChanges::NewFaceIsReady(uint32_t robot)
{
	for (Change& change : changes_)
		if (change.robot == robot)
			change.isFaceReady = true;
}

bool FaceChanges::TakeReturn(uint32_t robot)
{
	const auto isIt = [robot](const Return& it) { return it.robot == robot; };
	const auto found = std::find_if(returns_.begin(), returns_.end(), isIt);
	if (found == returns_.end())
		return false;
	returns_.erase(found);
	return true;
}

void FaceChanges::Leave()
{
	for (const Change& change : changes_)
		change.copy->TakeOff(change.robot, change.ref);
	changes_.clear();
	seen_.clear();
	returns_.clear();
}

// ---------------------------------------------------------------- noticing it

// Takes the name out of a path. False if it isn't the picture of a robot.
bool FaceChanges::ReadFaceName(const char* path, FaceName& name)
{
	const char* fileName = strrchr(path, '\\');
	const char* end = fileName ? strchr(fileName, '_') : nullptr;
	if (!end || end - fileName >= static_cast<ptrdiff_t>(sizeof(name.text)))
		return false;
	if (fileName - path < static_cast<ptrdiff_t>(kFaceFolderLength) ||
	    _strnicmp(fileName - kFaceFolderLength, kFaceFolder, kFaceFolderLength))
		return false;
	int length = 0;
	for (const char* letter = fileName + 1; letter < end; ++letter)
		name.text[length++] = static_cast<char>(tolower(static_cast<unsigned char>(*letter)));
	name.text[length] = 0;
	return true;
}

// The robots near the player and whose faces they have. Negative if that can't be read now.
int FaceChanges::FindRobots(RobotWithFace* found, int most)
{
	return engine::Guarded(-1, [=] {
		engine::NearCreature creatures[engine::kMostCreatures];
		const int creatureCount = engine::CreaturesNear(creatures, kNear);
		int count = 0;
		for (int i = 0; i < creatureCount && count < most; ++i)
		{
			void* ref = creatures[i].ref;
			void* screen = engine::PictureShaderOf(engine::GlassOf(ref));
			const char* path = engine::PathIfLoaded(engine::TextureOn(screen));
			RobotWithFace& robot = found[count];
			if (!path || !ReadFaceName(path, robot.face))
				continue;
			robot.robot = creatures[i].id;
			robot.ref = ref;
			robot.screen = screen;
			robot.isDown = engine::StateOf(ref) == engine::ActorState::kDown;
			++count;
		}
		return count;
	});
}

void FaceChanges::Watch(double now)
{
	RobotWithFace found[kMostRobots];
	const int count = FindRobots(found, kMostRobots);
	if (count < 0)
		return;
	for (int i = 0; i < count; ++i)
		Notice(found[i], now);
	const auto isGone = [now](const SeenRobot& robot) { return now - robot.lastSeen > kForgetSeconds; };
	seen_.erase(std::remove_if(seen_.begin(), seen_.end(), isGone), seen_.end());
}

FaceChanges::SeenRobot* FaceChanges::Seen(uint32_t robot)
{
	for (SeenRobot& seen : seen_)
		if (seen.robot == robot)
			return &seen;
	return nullptr;
}

void FaceChanges::Notice(const RobotWithFace& found, double now)
{
	SeenRobot* seen = Seen(found.robot);
	if (!seen)
	{
		seen_.push_back({found.robot, found.face, now, now});
		FacelessPicturesFor(ColourOf(found.face.text)).MakeNext();
		return;
	}
	seen->lastSeen = now;
	// it snows in the colour that the screen had before: the pictures for that are ready
	FacelessPictures& pictures = FacelessPicturesFor(ColourOf(seen->face.text));
	if (!strcmp(seen->face.text, found.face.text))
	{
		pictures.MakeNext();
		return;
	}
	const bool isBlank = !strncmp(found.face.text, kBlankFace, sizeof(kBlankFace) - 1);
	const bool isSettled = now - seen->since > kSettledSeconds;
	if (isSettled && !found.isDown && !isBlank && !IsChanging(found.robot) && pictures.AreReady())
		Begin(found, seen->face, now);
	seen->face = found.face;
	seen->since = now;
}

// ---------------------------------------------------------------- showing it

void FaceChanges::Begin(const RobotWithFace& found, const FaceName& before, double now)
{
	Change change = {&copies_.TakeFree(), found.robot, found.ref, now, &ColourOf(before.text)};
	change.isVictor = !strcmp(found.face.text, kVictorsFace) || !strcmp(before.text, kVictorsFace);
	change.copy->PutOn(found.screen);
	change.copy->SetPicture(TextureAt(change, 0));
	if (++cracklesInFrame_ <= kMostCrackles)
		sound_effects::PlayCrackle(found.ref, sound_effects::Crackle::kLoud);
	Log("reboot: %08X: %s becomes %s", found.robot, before.text, found.face.text);
	changes_.push_back(change);
}

// False when it is over.
bool FaceChanges::Continue(Change& change, double now)
{
	const double seconds = now - change.began;
	const double least = change.isVictor ? kVictorSeconds : g_config.rebootSeconds - kReadyEarlySeconds;
	const bool isLate = seconds > g_config.rebootSeconds + kPatienceSeconds;
	if (isLate || (seconds > least && change.isFaceReady))
	{
		End(change, now);
		return false;
	}
	change.copy->SetPicture(TextureAt(change, seconds));
	return true;
}

void FaceChanges::End(const Change& change, double now)
{
	change.copy->TakeOff(change.robot, change.ref);
	isFaceDue_ = true;
	returns_.push_back({change.robot, now});
	Log("reboot: %08X is back after %.1f s%s", change.robot, now - change.began,
	    change.isFaceReady ? "" : ", though its new face isn't ready");
}

IDirect3DTexture9* FaceChanges::TextureAt(const Change& change, double seconds)
{
	const bool isShort = g_config.rebootSeconds < kWholeShowSeconds;
	const double shownAs = isShort ? seconds * kWholeShowSeconds / g_config.rebootSeconds : seconds;
	return FacelessPicturesFor(*change.colour).At(PictureAt(shownAs, change.isVictor, change.robot));
}

int FaceChanges::PictureAt(double seconds, bool isVictor, uint32_t robot)
{
	// snow, then it goes off, is dark for a moment, comes on again, and snows until the new face is there
	constexpr int kSnows = -1;
	static constexpr int kOffSteps[] = {kSnows, kSnows, kSnows, 3, 4, 5, 6, 7, 8, 8, 8, 8, 6, 4, 3};
	const int step = static_cast<int>(seconds / face::kStepSeconds);
	const bool isPast = step >= static_cast<int>(std::size(kOffSteps));
	const int offStep = isVictor || isPast ? kSnows : kOffSteps[(std::max)(step, 0)];
	if (offStep != kSnows)
		return FacelessPictures::OffPicture(offStep);
	// an uneven order, so that the few pictures of snow aren't told apart
	return (step * 7 + step / 3 + static_cast<int>(robot % 4)) % FacelessPictures::kSnow;
}

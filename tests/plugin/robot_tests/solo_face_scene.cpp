// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See solo_face_scene.h.
#include "solo_face_scene.h"

#include "test_settings.h"

#include <algorithm>
#include <utility>

namespace
{
	using namespace made_up_game;

	constexpr const char* kVictorPicture = "textures\\creatures\\securitron\\Victor_Neutral.dds";
	constexpr const char* kJanePicture = "textures\\creatures\\securitron\\Jane_Neutral.dds";
	constexpr const char* kPolicePicture = "textures\\creatures\\securitron\\policebot.dds";
	constexpr const wchar_t* kYesMansFace = L"ScreenPresence_YesMan.dat";
	constexpr const wchar_t* kMarilynsFace = L"ScreenPresence_Marilyn.dat";

	const SoloRobot kVictor = {
		"victor", "RobotVictor", kVictorPicture, kPolicePicture,
		0x001073E8, face::kPictureLevels, {250, 255, 300, 285}, nullptr, 0, 0,
		&Config::victorColour};
	const SoloRobot kJane = {
		"jane", "FemaleAdult05", kJanePicture, kVictorPicture,
		0x00116A52, face::kPictureLevels, {224, 297, 288, 342}, nullptr, 0, 0x00157262,  // Victor stands beside her
		&Config::janeColour};
	const SoloRobot kMarilyn = {
		"marilyn", "FemaleAdult02", "textures\\creatures\\securitron\\Marilyn_Neutral.dds", kJanePicture,
		0x00116A51, face::kPictureLevels, {224, 299, 292, 345}, kMarilynsFace, 0,
		0x00116A52,  // Jane stands beside her
		&Config::marilynColour};
	const SoloRobot kYesMan = {
		"yes-man", "RobotYesMan", "textures\\creatures\\securitron\\YesMan_Neutral.dds", kPolicePicture,
		0x001164FA, face::kPictureLevels, {207, 297, 318, 392}, kYesMansFace, 0, 0,
		&Config::yesManColour};
	const SoloRobot kYesManOnBigScreen = {
		"yes-man-screen", "RobotYesMan", "textures\\dungeons\\nvlucky38\\NVPenthouseMetalConsoleScreenYesMan.dds",
		"textures\\dungeons\\nvlucky38\\NVPenthouseMetalConsoleScreenLost.dds",
		0x0016A21E, face::kBigScreenLevels, {186, 312, 318, 430}, kYesMansFace, 154, 0,
		&Config::yesManColour};

	constexpr TextureSize kGameSize = {256, 256, 9};
	constexpr Shift kHeadMoves = {4, 4, 7, 7};

	// A mouth that is further open than this is seen to be open. The big screen is dark: everything changes less there.
	constexpr double kOpen = 6;
	constexpr double kOpenOnBigScreen = 3;
}

const SoloRobot* FindSoloRobot(const std::string& name)
{
	for (const SoloRobot* robot : {&kVictor, &kJane, &kMarilyn, &kYesMan, &kYesManOnBigScreen})
	{
		if (name == robot->name)
			return robot;
	}
	return nullptr;
}

SoloFaceScene::SoloFaceScene(const SoloRobot& itsWho, const Voices& itsVoices) :
	who(itsWho), voices(itsVoices), picture(graphics, itsWho.picture, kGameSize),
	beside(graphics, itsWho.besidePicture, kGameSize), robot(itsWho.id, game.room),
	mouth_(itsWho.mouth, kGreen, kHeadMoves, itsWho.faceFile ? 3 : 1),
	film_("film.mp4", kSeenSize, kSeenSize, 1 / Frames::kSeconds)
{
	ListTextures({&picture, &beside});
	robot.MoveTo(kRobotEast);
	robot.SetModel(&unknownModel_);
	game.Add(robot);
	if (who.besideId)
	{
		besideRobot_.emplace(who.besideId, game.room);
		besideRobot_->MoveTo(kRobotEast);
		besideRobot_->SetModel(&unknownModel_);
		game.Add(*besideRobot_);
	}
	ReadSettingsWithoutGlass();
	frames.afterFrame = [this] { LookAtScreen(); };
}

void SoloFaceScene::Run(double seconds)
{
	mostOpen = 0;
	frames.Run(seconds);
}

void SoloFaceScene::LookAtScreen()
{
	Picture half;
	if (ReadTexture(picture.Shown(), 1, half))
		seen = Cut(half, who.bigScreenLeft, 0, kSeenSize, kSeenSize);
	const double opening = mouth_.Opening(seen);
	openings.push_back(opening);
	mostOpen = (std::max)(mostOpen, opening);
	if (opening > (who.IsBigScreen() ? kOpenOnBigScreen : kOpen) && firstOpenAt < 0)
		firstOpenAt = TimeNow();
	film_.Add(seen);
}

void SoloFaceScene::RememberWaiting()
{
	if (!who.faceFile)
	{
		RememberOnlyThis();
		return;
	}
	FaceArtist artist(who.faceFile);
	const face::Manners& manners = artist.Manners();
	face::Expression shut;
	std::vector<Picture> waiting = {DrawWaiting(artist, shut), DrawWaiting(artist, manners.calm)};
	for (const face::Expression& passing : manners.passing)
		waiting.push_back(DrawWaiting(artist, passing));
	mouth_.SetWaitingPictures(std::move(waiting));
}

// Only the mouth of that expression.
Picture SoloFaceScene::DrawWaiting(FaceArtist& artist, const face::Expression& expression) const
{
	face::Pose pose;
	pose.expression.mouth = expression.mouth;
	const Picture drawn = who.IsBigScreen() ? artist.DrawBigScreen(pose) : artist.Draw(pose);
	return Cut(drawn, who.bigScreenLeft, 0, kSeenSize, kSeenSize);
}

PlayingSound* SoloFaceScene::Say(const std::string& line, VoiceState state)
{
	return game.audio.Start(VoicePath(who.voiceFolder, line), state);
}

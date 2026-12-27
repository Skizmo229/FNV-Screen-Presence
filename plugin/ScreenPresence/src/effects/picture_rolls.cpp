// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See picture_rolls.h.
#include "picture_rolls.h"

#include "../engine/memory.h"
#include "../engine/references.h"
#include "../engine/scene.h"
#include "../settings/config.h"
#include "../util/log.h"

#include <algorithm>

PictureRolls g_pictureRolls;

void PictureRolls::Frame(double now)
{
	NoticeSettings(now);
	if (lookTimer_.IsDue(now))
		Look(now);
	for (const auto& picture : pictures_)
	{
		if (picture->IsOnBigScreen())
			picture->FollowGame(now, bigScreenRolls_);
		else
			picture->PlayGlitches(now);
	}
}

// If the time between the rolls on the big screens has been changed in the menu, that counts at once.
void PictureRolls::NoticeSettings(double now)
{
	if (bigScreenRollEvery_ == g_config.bigScreenRollEvery)
		return;
	bigScreenRollEvery_ = g_config.bigScreenRollEvery;
	for (const auto& picture : pictures_)
		picture->PlanGameRoll(now);
}

// Takes the pictures that are new here, and gives back those that are gone.
void PictureRolls::Look(double now)
{
	FoundPicture found[kMostPictures];
	const int count = FindPictures(found);
	if (count < 0)
		return;
	for (const auto& picture : pictures_)
		picture->ClearOwners();
	for (int i = 0; i < count; ++i)
	{
		RollingPicture* picture = PictureOf(found[i], now);
		if (!picture)
			continue;
		CareForLight(*picture, found[i].material);
		picture->AddOwner(found[i].id);
	}
	for (size_t i = pictures_.Count(); i-- > 0;)
		if (!pictures_[i].HasOwners())
			Drop(i);
}

// The picture that was found, taken from the game if it wasn't before. Null if the game has not moved it yet.
RollingPicture* PictureRolls::PictureOf(const FoundPicture& found, double now)
{
	for (const auto& picture : pictures_)
		if (picture->Texturing() == found.texturing)
			return picture.get();
	return pictures_.Free().Take(found, now) ? &pictures_.UseFree() : nullptr;
}

// Takes the light of a robot's glass, unless another picture has it already: robots of one kind may share it.
void PictureRolls::CareForLight(RollingPicture& picture, void* material)
{
	if (picture.HasLight())
	{
		picture.TakeNewLightControllers();
		return;
	}
	const auto hasIt = [=](const auto& other) { return other->Material() == material; };
	if (material && std::none_of(pictures_.begin(), pictures_.end(), hasIt))
		picture.TakeLight(material);
}

void PictureRolls::Drop(size_t index)
{
	pictures_[index].GiveBack();
	pictures_.SetFree(index);
}

void PictureRolls::Leave(const char* why)
{
	if (!pictures_.Count())
		return;
	Log("rolls: %s: %zu screen(s) given back; the big ones rolled %d time(s), %d more held back", why,
	    pictures_.Count(), bigScreenRolls_.shown, bigScreenRolls_.heldBack);
	while (pictures_.Count())
		Drop(pictures_.Count() - 1);
	lookTimer_.Reset();
}

void PictureRolls::RollInDrawing(uint32_t id, double now, crt_glass::View& view)
{
	for (const auto& picture : pictures_)
	{
		if (picture->IsFace() && picture->IsOn(id))
		{
			picture->RollInDrawing(now, view);
			return;
		}
	}
}

bool PictureRolls::HidesGameRoll(uint32_t robot, double now)
{
	for (const auto& picture : pictures_)
		if (picture->IsOn(robot))
			return !picture->IsOnBigScreen() && !picture->ShowsGame(now);
	return false;
}

void PictureRolls::ReleaseLight(uint32_t robot)
{
	for (const auto& picture : pictures_)
		if (picture->IsOn(robot))
			picture->ReleaseLight();
}

void PictureRolls::AllowLight(uint32_t robot)
{
	for (const auto& picture : pictures_)
		if (picture->IsOn(robot))
			picture->AllowLight();
}

uint32_t PictureRolls::RobotShowing(const char* file) const
{
	return engine::Guarded(0u, [&] {
		for (const auto& picture : pictures_)
		{
			if (picture->IsOnBigScreen() || !picture->HasOwners())
				continue;
			const void* robot = engine::FormById(picture->FirstOwner());
			if (robot && engine::ShowsPicture(engine::GlassOf(robot), file))
				return picture->FirstOwner();
		}
		return 0u;
	});
}

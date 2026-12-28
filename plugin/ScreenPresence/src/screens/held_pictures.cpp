// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See held_pictures.h.
#include "held_pictures.h"

#include "../engine/game_data.h"
#include "../engine/memory.h"
#include "../engine/scene.h"

#include <algorithm>

namespace
{
	constexpr int kMostPictures = 8;     // on one screen
	constexpr float kSeen = 0.5f;        // with less, a face isn't there at all
	constexpr float kNearlyAll = 0.95f;  // of what it was; the animations never keep it quite the same
}

void HeldPictures::Frame(void* screen, const char* file, double now)
{
	if (screen != screen_)
		Leave();
	screen_ = screen;
	if (!screen)
		return;
	if (lookTimer_.IsDue(now))
		Look(file);
	if (!AreTaken() || FaceFades() || FaceWanted() < kSeen)
		return;
	for (const auto& picture : pictures_)
		picture->before = picture->fade.Wanted();
}

void HeldPictures::Leave()
{
	face_ = nullptr;
	screen_ = nullptr;
	while (pictures_.Count())
	{
		const size_t last = pictures_.Count() - 1;
		pictures_[last].fade.ShowWanted();
		pictures_[last].fade.GiveBack();
		pictures_.SetFree(last);
	}
	lookTimer_.Reset();
}

float HeldPictures::FaceWanted() const
{
	return face_ ? face_->fade.Wanted() : 0;
}

bool HeldPictures::FaceFades() const
{
	return face_ && face_->before > 0 && FaceWanted() < face_->before * kNearlyAll;
}

void HeldPictures::Show(bool asTheyWere)
{
	for (const auto& picture : pictures_)
		picture->fade.Show(asTheyWere ? picture->before : picture->fade.Wanted());
}

// Takes the pictures that aren't taken yet. If the game has built the screen anew, it begins from the start.
void HeldPictures::Look(const char* file)
{
	void* materials[kMostPictures];
	bool isFace[kMostPictures];
	const int count = engine::Guarded(-1, [&] {
		void* parts[kMostPictures];
		const int partCount = engine::PartsNamed(screen_, engine::kParts_BigScreenPictures, parts, kMostPictures);
		for (int i = 0; i < partCount; ++i)
		{
			materials[i] = engine::MaterialOf(parts[i]);
			isFace[i] = engine::ShowsPicture(parts[i], file);
		}
		return partCount;
	});
	if (count < 0)
		return;
	const bool areAllHere = std::all_of(pictures_.begin(), pictures_.end(), [&](const auto& picture) {
		return std::find(materials, materials + count, picture->fade.Real()) != materials + count;
	});
	if (!areAllHere)
	{
		void* const screen = screen_;
		Leave();
		screen_ = screen;
	}
	for (int i = 0; i < count; ++i)
	{
		if (!materials[i] || Has(materials[i]) || !pictures_.Free().fade.Take(materials[i]))
			continue;
		Picture& picture = pictures_.UseFree();
		picture.before = 0;
		if (isFace[i])
			face_ = &picture;
	}
	for (const auto& picture : pictures_)
		picture->fade.TakeNewControllers();
}

bool HeldPictures::Has(const void* material) const
{
	return std::any_of(pictures_.begin(), pictures_.end(),
	                   [=](const auto& picture) { return picture->fade.Real() == material; });
}

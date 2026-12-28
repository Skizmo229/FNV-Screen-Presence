// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See finished_drawings.h.
#include "finished_drawings.h"

#include "../faces/drawing/face_drawing.h"
#include "../faces/drawing/smaller_copies.h"
#include "../settings/config.h"
#include "smoke_loop.h"

#include <exception>
#include <utility>

namespace
{
	// Drawings whose smoke isn't laid over them later have it from different moments of the loop: so many steps from
	// one to the next. The still smoke of the others does the same.
	constexpr size_t kSmokeStepsApart = 31;
	constexpr int kStillSmokeStepsApart = 37;

	// How many times smaller than a live drawing they are.
	constexpr int kPart = 2;
	constexpr int kSmallPart = 4;
}

void FinishedDrawings::Start(const std::wstring& faceFile, const face::FaceLook& look, std::vector<PlannedDrawing> plan)
{
	isStarted_ = true;
	isDrawn_ = false;
	busy_.Set(true);
	const bool hasSmoke = g_config.smoke;
	thread_ = std::thread([this, faceFile, look, hasSmoke, plan = std::move(plan)]() mutable {
		try
		{
			Draw(faceFile, look, hasSmoke, plan);
		}
		catch (const std::exception&)  // out of memory: the game's own picture stays
		{
			drawings_.clear();
		}
		isDrawn_ = true;
		busy_.Set(false);
	});
}

// On the thread.
void FinishedDrawings::Draw(const std::wstring& faceFile, const face::FaceLook& look, bool hasSmoke,
                            std::vector<PlannedDrawing>& plan)
{
	const auto artist = std::make_unique<face::FaceDrawing>();
	if (!artist->Load(faceFile, look))
		return;
	std::vector<uint8_t> whole;
	constexpr size_t kWholeBytes =
		static_cast<size_t>(face::kPictureSize) * face::kPictureSize * face::kBytesPerPoint;
	for (PlannedDrawing& planned : plan)
	{
		if (stops_)
			return;
		const bool isLasting = planned.use == DrawingUse::kLasting;
		artist->HoldStill(planned.pose, kSmokeStepsApart * drawings_.size() * face::kStepSeconds);
		if (isLasting || !hasSmoke)
			planned.pose.smoke.trail.clear();
		artist->Draw(planned.pose, whole);
		Drawing drawing;
		drawing.smokeFrom = planned.pose.smoke.from;
		drawing.getsSmoke = isLasting && hasSmoke && artist->Face().Smokes();
		drawing.isSmall = planned.use == DrawingUse::kBlurred;
		// the smaller copies of the live drawing are the finished one with its own copies
		const size_t skipped = drawing.isSmall ? kWholeBytes + kWholeBytes / 4 : kWholeBytes;
		drawing.points.assign(whole.begin() + skipped, whole.end());
		drawings_.push_back(std::move(drawing));
	}
}

void FinishedDrawings::MakeNextTexture()
{
	if (!isStarted_ || !isDrawn_ || textureCount_ == drawings_.size())
		return;
	Drawing& drawing = drawings_[textureCount_];
	const int part = drawing.isSmall ? kSmallPart : kPart;
	const int levelsLess = drawing.isSmall ? 2 : 1;
	auto texture = std::make_unique<ScreenTexture>("group");
	if (!texture->EnsureSize(face::kPictureSize / part, face::kPictureSize / part, face::kPictureLevels - levelsLess))
		return;
	texture->Upload(drawing.points);
	if (!drawing.getsSmoke)
		std::vector<uint8_t>().swap(drawing.points);
	drawing.texture = std::move(texture);
	++textureCount_;
}

const std::vector<uint8_t>* FinishedDrawings::WithoutSmoke(int i) const
{
	return drawings_[i].getsSmoke ? &drawings_[i].points : nullptr;
}

void FinishedDrawings::LayStillSmoke(SmokeLoop& smoke, bool red)
{
	if (!AreReady() || smokeCount_ == drawings_.size())
		return;
	const int i = static_cast<int>(smokeCount_++);
	const std::vector<uint8_t>* drawing = WithoutSmoke(i);
	if (!drawing)
		return;
	const PlacedSmoke placed = smoke.Place(SmokeFrom(i), i * kStillSmokeStepsApart, red);
	smoke.LayOver(*drawing, placed, smoke.AreaOf(placed), Texture(i));
}

void FinishedDrawings::Free()
{
	stops_ = true;
	if (thread_.joinable())
		thread_.join();
	stops_ = false;
	for (Drawing& drawing : drawings_)
		if (drawing.texture)
			drawing.texture->Free();
	drawings_.clear();
	textureCount_ = 0;
	smokeCount_ = 0;
	isStarted_ = false;
	isDrawn_ = false;
}

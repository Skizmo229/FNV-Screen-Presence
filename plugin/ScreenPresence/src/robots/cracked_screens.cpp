// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See cracked_screens.h.
#include "cracked_screens.h"

#include "../faces/drawing/smaller_copies.h"
#include "../faces/face_limits.h"
#include "../settings/config.h"
#include "../util/log.h"

#include <algorithm>
#include <cstring>
#include <utility>

// never destroyed: the game may still show its textures while it exits
CrackedScreens& g_crackedScreens = *new CrackedScreens;

namespace
{
	// So little of a screen has to be left for each stage. 0 is what the game calls crippled.
	constexpr double kConditionOf[crt_glass::kCrackStages] = {1, 0.85, 0.5, 0.02};

	constexpr int kSize = face::kPictureSize / 2;     // as the finished drawings; what is smaller is enlarged
	constexpr int kLevels = face::kPictureLevels - 1;
	constexpr int kMostInFrame = 1;                   // it takes 2 or 3 ms; the others wait for the next frame
	constexpr int kForgottenAfterFrames = 1000;
	constexpr int kKeptFrames = 100;                  // that nobody has needed a texture: it may be wanted again soon

	int StageOf(double condition)
	{
		int stage = crt_glass::kWholeGlass;
		while (stage + 1 < crt_glass::kCrackStages && condition <= kConditionOf[stage + 1])
			++stage;
		return stage;
	}

	// Copies a square picture of half that size into one of kSize; between the points it is mixed.
	void EnlargeTwice(const D3DLOCKED_RECT& from, uint8_t* to)
	{
		constexpr int kHalf = kSize / 2;
		const auto pointAt = [&](int x, int y) {
			const int row = std::clamp(y, 0, kHalf - 1);
			return static_cast<const uint8_t*>(from.pBits) + static_cast<size_t>(row) * from.Pitch +
			       static_cast<size_t>(std::clamp(x, 0, kHalf - 1)) * face::kBytesPerPoint;
		};
		for (int y = 0; y < kSize; ++y)
		{
			const int besideY = y / 2 + (y % 2 ? 1 : -1);
			for (int x = 0; x < kSize; ++x, to += face::kBytesPerPoint)
			{
				const int besideX = x / 2 + (x % 2 ? 1 : -1);
				const uint8_t* nearest = pointAt(x / 2, y / 2);
				const uint8_t* across = pointAt(besideX, y / 2);
				const uint8_t* down = pointAt(x / 2, besideY);
				const uint8_t* aslant = pointAt(besideX, besideY);
				for (int i = 0; i < face::kBytesPerPoint; ++i)
					to[i] = static_cast<uint8_t>((9 * nearest[i] + 3 * across[i] + 3 * down[i] + aslant[i] + 8) / 16);
			}
		}
	}
}

crt_glass::CrackLook CrackedScreens::LookOf(uint32_t robot, double condition)
{
	int stage = g_config.crackedGlass ? StageOf(condition) : crt_glass::kWholeGlass;
	const auto found = broken_.find(robot);
	if (stage == crt_glass::kWholeGlass)
	{
		// repaired: the next time it breaks in another way. Switched off: it keeps its cracks for later.
		if (found != broken_.end() && g_config.crackedGlass)
			broken_.erase(found);
		return {};
	}
	if (found == broken_.end())
		broken_[robot] = {patterns_.Draw((1u << crt_glass::kCrackPatterns) - 1), crt_glass::kWholeGlass};
	Broken& broken = broken_[robot];
	stage = (std::max)(stage, broken.stage);  // some repair themselves: glass doesn't grow together crack by crack
	if (stage != broken.stage)
		Log("cracks: %08X: %.0f %% of its screen left, stage %d, pattern %d", robot, condition * 100, stage,
		    broken.pattern);
	broken.stage = stage;
	wholeFrames_ = 0;
	return {stage, broken.pattern};
}

crt_glass::CrackLook CrackedScreens::KnownLookOf(uint32_t robot) const
{
	const auto found = broken_.find(robot);
	return found == broken_.end() || !g_config.crackedGlass ?
	           crt_glass::CrackLook{} :
	           crt_glass::CrackLook{found->second.stage, found->second.pattern};
}

CrackedScreens::Screen& CrackedScreens::ScreenOf(uint32_t robot, Use use)
{
	for (Screen& screen : screens_)
		if (screen.robot == robot && screen.use == use)
			return screen;
	screens_.push_back({robot, use, std::make_unique<ScreenTexture>("cracked")});
	return screens_.back();
}

IDirect3DTexture9* CrackedScreens::Show(uint32_t robot, Use use, IDirect3DTexture9* picture, bool moves, double now)
{
	const crt_glass::CrackLook look = KnownLookOf(robot);
	if (!picture || look.stage == crt_glass::kWholeGlass)
		return picture;
	Screen& screen = ScreenOf(robot, use);
	screen.unusedFrames = 0;
	const long long step = moves ? static_cast<long long>(now / face::kStepSeconds) : 0;
	const bool isDone = screen.shows == picture && screen.look == look && screen.step == step;
	IDirect3DTexture9* const before = screen.shows ? screen.texture->Texture() : picture;
	if (isDone || composed_ >= kMostInFrame)
		return before;
	if (!screen.cracks || screen.cracks->LookOfThese() != look)
	{
		auto cracks = crt_glass::CracksIfReady(kSize, look);
		if (!cracks)
			return before;
		screen.cracks = std::move(cracks);
	}
	++composed_;
	if (!Compose(picture, *screen.cracks, *screen.texture))
		return picture;
	screen.shows = picture;
	screen.look = look;
	screen.step = step;
	return screen.texture->Texture();
}

// Our textures are managed: Direct3D has them in the memory as well, so they can be read at once.
bool CrackedScreens::Compose(IDirect3DTexture9* picture, const crt_glass::Cracks& cracks, ScreenTexture& texture)
{
	D3DSURFACE_DESC size = {};
	D3DLOCKED_RECT from = {};
	if (FAILED(picture->GetLevelDesc(0, &size)) || size.Width != size.Height ||
	    (size.Width != kSize && size.Width * 2 != kSize) || !texture.EnsureSize(kSize, kSize, kLevels) ||
	    FAILED(picture->LockRect(0, &from, nullptr, D3DLOCK_READONLY)))
		return false;
	points_.resize(face::BytesWithCopies(kSize));
	constexpr size_t kRowBytes = static_cast<size_t>(kSize) * face::kBytesPerPoint;
	if (size.Width == kSize)
		for (int y = 0; y < kSize; ++y)
			memcpy(&points_[y * kRowBytes], static_cast<const uint8_t*>(from.pBits) + y * from.Pitch, kRowBytes);
	else
		EnlargeTwice(from, points_.data());
	picture->UnlockRect(0);
	cracks.Draw(points_.data());
	face::MakeSmallerCopies(points_.data(), kSize);
	texture.Upload(points_);
	return true;
}

void CrackedScreens::Keep(uint32_t robot, Use use)
{
	for (Screen& screen : screens_)
		if (screen.robot == robot && screen.use == use)
			screen.unusedFrames = 0;
}

void CrackedScreens::EndFrame()
{
	composed_ = 0;
	for (Screen& screen : screens_)
		++screen.unusedFrames;
	const auto isUnused = [](const Screen& screen) { return screen.unusedFrames > kKeptFrames; };
	for (Screen& screen : screens_)
		if (isUnused(screen))
			screen.texture->Free();
	screens_.erase(std::remove_if(screens_.begin(), screens_.end(), isUnused), screens_.end());
	if (++wholeFrames_ == kForgottenAfterFrames)
		crt_glass::ForgetCracks();
}

void CrackedScreens::Leave()
{
	for (Screen& screen : screens_)
		screen.texture->Free();
	screens_.clear();
	for (auto& [robot, broken] : broken_)
		broken.stage = crt_glass::kWholeGlass;
	std::vector<uint8_t>().swap(points_);
	crt_glass::ForgetCracks();
}

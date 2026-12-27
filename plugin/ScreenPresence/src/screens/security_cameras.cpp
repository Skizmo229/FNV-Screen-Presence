// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See security_cameras.h.
#include "security_cameras.h"

#include "../engine/game_data.h"
#include "../engine/references.h"
#include "../settings/config.h"
#include "../util/clock.h"
#include "../util/log.h"
#include "../util/paths.h"
#include "cameras/screen_places.h"

#include <windows.h>
#include <d3d9.h>

#include <cstring>
#include <optional>

namespace
{
	constexpr uint32_t kAllParts = (1u << kScreenParts) - 1;
	constexpr float kNear = 4000;  // from the console, in the game's units
	constexpr double kSecondsBetweenLooks = 0.5;
	constexpr double kSecondsUntilGone = 3;
	constexpr double kSecondsBetweenApplies = 0.25;  // the game may have loaded its picture anew

	CameraSettings SettingsNow()
	{
		return {g_config.cameraPan, g_config.cameraNoise / 100.0, g_config.cameraSwitchEvery, g_config.cameraLostEvery};
	}
}

SecurityCameras::SecurityCameras()
{
	picture_.SetFile("nvpenthousemetalconsolescreen01.dds");
	glow_.SetFile("nvpenthousemetalconsolescreen01_g.dds");
}

void SecurityCameras::Frame()
{
	if (!g_config.penthouseCameras || isUnusable_)
	{
		Leave("switched off");
		return;
	}
	const double now = NowSeconds();
	LookForConsole(now);
	if (now - hereAt_ > kSecondsUntilGone)
	{
		Leave("gone");
		return;
	}
	if (worker_.IsRunning())
		worker_.SetSettings(SettingsNow());
	else
	{
		Log("cameras: here");
		partsThere_ = 0;
		worker_.Start(PluginFolder() + L"\\ScreenPresence_Cameras.dat", SettingsNow());
	}
	if (worker_.HasFailed())
	{
		Log("cameras: can't use ScreenPresence_Cameras.dat; the game's own picture stays");
		Leave("failed");
		isUnusable_ = true;
		return;
	}
	TakePicture();
	if (partsThere_ == kAllParts)
		ShowPictures(now);
}

// Now and then: is one of the big screens near? The small ones are on the same console.
void SecurityCameras::LookForConsole(double now)
{
	if (now < lookAt_)
		return;
	lookAt_ = now + kSecondsBetweenLooks;
	const engine::Nearest console = engine::NearestOf(engine::kBigScreens);
	if (console.IsHere() && console.distance < kNear && (worker_.IsRunning() || picture_.IsLoaded()))
		hereAt_ = now;
}

// Only one part of the texture in each frame, so that none takes long.
void SecurityCameras::TakePicture()
{
	const std::optional<PaintedScreen> picture = worker_.Take();
	if (!picture)
		return;
	for (ScreenTexture* texture : {&picture_, &glow_})
		if (!texture->EnsureSize(kCameraTextureSize, kCameraTextureSize, kCameraTextureLevels))
			return;
	Upload(picture_, picture->part, picture->points);
	Upload(glow_, picture->part, picture->glow);
	partsThere_ |= 1u << picture->part;
}

void SecurityCameras::ShowPictures(double now)
{
	if (now >= applyAt_)
	{
		applyAt_ = now + kSecondsBetweenApplies;
		picture_.Apply();
		glow_.Apply();
	}
	placesOfPictures_.Frame(now);
}

// Copies the picture of one screen, and its smaller copies, to its place in the texture.
void SecurityCameras::Upload(ScreenTexture& texture, int part, const std::vector<uint32_t>& points)
{
	const ScreenPlace& place = kScreenPlaces[part];
	const uint32_t* from = points.data();
	for (int level = 0; level < kCameraTextureLevels; ++level)
	{
		const int size = place.size >> level;
		const int x = place.x >> level;
		const int y = place.y >> level;
		const RECT area = {x, y, x + size, y + size};
		D3DLOCKED_RECT locked;
		if (SUCCEEDED(texture.Texture()->LockRect(level, &locked, &area, 0)))
		{
			uint8_t* const to = static_cast<uint8_t*>(locked.pBits);
			for (int row = 0; row < size; ++row)
				memcpy(to + static_cast<size_t>(row) * locked.Pitch, from + static_cast<size_t>(row) * size,
				       static_cast<size_t>(size) * sizeof(uint32_t));
			texture.Texture()->UnlockRect(level);
		}
		from += static_cast<size_t>(size) * size;
	}
	texture.CountUpload();
}

void SecurityCameras::Leave(const char* why)
{
	if (!worker_.IsRunning())
		return;
	worker_.Stop();
	Log("cameras: %s; %d pictures, %.1f ms each", why, picture_.Uploads(), worker_.AverageDrawMs());
	placesOfPictures_.Leave();
	picture_.Free();
	glow_.Free();
	picture_.ResetCounters();
	partsThere_ = 0;
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See playback.h.
#include "playback.h"

#include "../effects/sound_effects.h"
#include "../settings/config.h"
#include "../util/log.h"

#include <windows.h>

#include <mfapi.h>

#include <utility>

namespace
{
	// The N editions of Windows don't have Media Foundation. The plugin only loads it here (/DELAYLOAD in build.ps1),
	// so the robots' faces work without it.
	bool HasMediaFoundation()
	{
		return LoadLibraryW(L"mfplat.dll") && LoadLibraryW(L"mfreadwrite.dll");
	}

	HRESULT Start()
	{
		if (!HasMediaFoundation())
			return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
		return MFStartup(MF_VERSION, MFSTARTUP_NOSOCKET);
	}
}

bool StartMediaFoundation()
{
	static const HRESULT s_result = Start();
	static bool s_isSaid = false;
	if (FAILED(s_result) && !s_isSaid)
	{
		Notify("Screen Presence: Media Foundation failed to start (0x%08X)", static_cast<unsigned>(s_result));
		s_isSaid = true;
	}
	return SUCCEEDED(s_result);
}

void UseSettings(ClipPlayer& player, std::function<void*()> screen)
{
	player.tuning.videoDelayMs = g_config.videoDelayMs;
	player.tuning.hideJumps = g_config.jumpGlitches;
	player.tuning.jumpSpeed = PlayerTuning::kUsualJumpSpeed * g_config.jumpGlitchFrom / 100.0;
	if (player.onGlitch)
		return;
	player.onGlitch = [screen = std::move(screen)] {
		if (void* object = screen())
			sound_effects::PlayCrackle(object, sound_effects::Crackle::kBigScreen);
	};
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See test_settings.h.
#include "test_settings.h"

#include "glass/glass_shape.h"
#include "glass/lens.h"
#include "settings/config.h"

namespace
{
	void RemoveGlass()
	{
		g_config.crtGlass = 0;
		g_config.bigScreenGlass = 0;
		g_config.scanLines = 0;
		g_config.bigScreenScanLines = 0;
		crt_glass::SetLook(crt_glass::kRobotScreen, {});
		crt_glass::SetLook(crt_glass::kBigScreen, {});
	}
}

void ReadSettingsWithoutGlass()
{
	LoadConfig();
	RemoveGlass();
}

void UseUsualSettings()
{
	g_config = Config{};
}

void SetRobotGlass(int percent)
{
	crt_glass::SetLook(crt_glass::kRobotScreen, {percent});
}

void SetRobotScanLines(int percent)
{
	crt_glass::SetLook(crt_glass::kRobotScreen, {0, percent});
}

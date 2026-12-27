// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Tries out a download that has been unpacked. packaging/package.py puts this program into its NVSE\Plugins, where the
// plugin is, and runs it there: it finds what the plugin would find, and plays one of Mr. House's videos.
#pragma once

// hasVideos: the second download, with the videos, has been unpacked as well.
void TestPackedMod(bool hasVideos);

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Victor's lines in a fight, of which the original game only ever lets him say a few: the plugin marks them as random,
// exactly as the patch YUP does, and touches nothing if anything isn't as expected.
#pragma once

#include <string>

// file: victor_fight_lines.txt, which has the marks of every line, with YUP and without.
void TestFightLines(const std::wstring& file);

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The settings with which the tests begin.
#pragma once

// Reads ScreenPresence.ini, which lies beside the program, and takes the curved glass away: most tests tell a mouth or
// an eye by comparing pictures, and those want them flat.
void ReadSettingsWithoutGlass();

// The usual values of everything, as if there were no settings file. How strongly the glass is drawn stays as it is.
void UseUsualSettings();

// How strong the glass of the robots' screens is, in percent. It counts for what is drawn from now on.
void SetRobotGlass(int percent);

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What a test program says. The runner (tools/screenpresence/testing/run_tests.py) counts the lines that begin with
// "ok" and "FAIL", and wants to see "ALL OK" at the end.
#pragma once

// Says whether something is as it should be. what: that, in a few words that also tell somebody what is wrong if it
// isn't.
void Check(bool isRight, const char* what);

// Says a number by which something is judged: a line that belongs to the next check. Used like printf, without the end
// of the line.
void Tell(const char* format, ...);

// The last line. Returns the exit code of the program: how many checks have failed.
int FinishChecks();

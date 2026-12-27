// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See checks.h. Everything is written at once, so that it is there even if the program crashes.
#include "checks.h"

#include <cstdarg>
#include <cstdio>

namespace
{
	int g_failures = 0;
}

void Check(bool isRight, const char* what)
{
	printf("%s  %s\n", isRight ? "ok  " : "FAIL", what);
	fflush(stdout);
	if (!isRight)
		++g_failures;
}

void Tell(const char* format, ...)
{
	printf("      ");
	va_list arguments;
	va_start(arguments, format);
	vprintf(format, arguments);
	va_end(arguments);
	printf("\n");
	fflush(stdout);
}

int FinishChecks()
{
	printf("%s\n", g_failures ? "SOMETHING FAILED" : "ALL OK");
	return g_failures;
}

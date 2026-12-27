// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See texture_number.h. The number is kept in the texture itself, as "private data", and goes with it.
#include "texture_number.h"

namespace
{
	// Under which name it is kept there; any that nobody else uses.
	constexpr GUID kNumberId = {0x5cee2b1a, 0x7d34, 0x4e0f, {0x9a, 0x61, 0x3c, 0x52, 0x8e, 0x17, 0xb0, 0x44}};

	int g_lastNumber = 0;
}

int NumberOf(IDirect3DTexture9* texture)
{
	int number = 0;
	DWORD size = sizeof(number);
	if (SUCCEEDED(texture->GetPrivateData(kNumberId, &number, &size)))
		return number;
	number = ++g_lastNumber;
	texture->SetPrivateData(kNumberId, &number, sizeof(number), 0);
	return number;
}

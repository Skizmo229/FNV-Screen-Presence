// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Tells textures from each other. Their addresses don't: Direct3D may give a new texture the address of one that has
// just been freed.
#pragma once

#include <windows.h>
#include <d3d9.h>

// The number of this texture; no other one ever has the same in a run of the program.
int NumberOf(IDirect3DTexture9* texture);

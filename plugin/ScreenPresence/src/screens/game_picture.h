// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Copies a picture of the game into a texture of our own: for a screen whose picture only partly makes way for a video
// (video_picture.h), so that the rest looks as before.
#pragma once

#include <windows.h>
#include <d3d9.h>

// Draws the first level of source over the whole of target, which is width x height points large and BGRX. False if
// source is null or neither DXT1 nor DXT5: the game's pictures of screens are one of the two.
bool CopyGamePicture(IDirect3DTexture9* source, IDirect3DTexture9* target, UINT width, UINT height);

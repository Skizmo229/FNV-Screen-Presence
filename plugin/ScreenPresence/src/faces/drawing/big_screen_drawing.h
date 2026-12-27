// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Yes Man on the big screen of the penthouse. That screen has a picture of its own, with a light of its own; his face
// is drawn on it as if it were a layer of paint: what it covers makes the light of the screen darker or lighter there.
#pragma once

#include "../../glass/picture_view.h"
#include "../face_file.h"
#include "../pose.h"
#include "sprite_painting.h"

#include <cstdint>
#include <vector>

namespace face
{
// Makes the picture as it is behind the glass, BGRX. upright: his head, put together; brightness: from the settings.
void DrawOnBigScreen(const FaceFile& face, const Canvas& upright, const Head& head, double brightness,
                     std::vector<uint8_t>& picture);

// The same picture as it is seen through the curved glass, and its smaller copies behind it. view: from where.
void PutBigGlassInFront(const BigScreen& screen, const std::vector<uint8_t>& picture, const crt_glass::View& view,
                        std::vector<uint8_t>& seen);
}

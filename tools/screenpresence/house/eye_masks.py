# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Which part of his face belongs to his eyes: where a blink that is put in may change something, and where never.

The outlines were drawn by hand on the first picture of the idle, in the part of it that bending.py works on.
"""
from __future__ import annotations

import functools
from collections.abc import Sequence
from typing import NamedTuple

import numpy as np
import torch
import torch.nn.functional as functional
from PIL import Image, ImageDraw

from .bending import DEVICE, EYE_PART, bent, blur, grid

Outline = Sequence[tuple[int, int]]

# Brow, lids and creases of each eye, and the frown between them
EYE_ZONES: Sequence[Outline] = (
    (
        (108, 150), (112, 122), (135, 97), (175, 93), (225, 97), (262, 122), (270, 150),
        (266, 185), (238, 212), (192, 224), (150, 214), (130, 187), (110, 172),
    ),
    (
        (306, 140), (318, 122), (345, 106), (380, 82), (420, 60), (452, 68), (480, 98),
        (485, 140), (472, 172), (442, 208), (400, 228), (358, 218), (324, 192), (306, 166),
    ),
    ((255, 150), (258, 100), (322, 100), (322, 150)),
)
# The openings of his eyes
EYES: Sequence[Outline] = (
    ((155, 160), (170, 146), (200, 143), (228, 152), (246, 168), (228, 186), (196, 192), (168, 184)),
    ((322, 176), (345, 158), (370, 146), (400, 143), (428, 152), (436, 168), (420, 184), (392, 190), (362, 184)),
)


class EyeMasks(NamedTuple):
    """Three masks, each 1 x 1 x height x width."""

    zone: torch.Tensor          # 0 at the border of EYE_ZONES and outside, 1 from 14 pixels inside
    eyes: torch.Tensor          # the openings, softly
    around: torch.Tensor        # the face around the zone, without ears, mouth and hair: how his head stands

    @property
    def face(self) -> torch.Tensor:
        """What matters when his whole face is laid on another one."""
        return self.around + self.zone * 0.7

    @property
    def open_eyes(self) -> torch.Tensor:
        """What matters when one pair of eyes is compared with another."""
        return self.eyes + 0.3 * self.zone

    def moved(self, bends: torch.Tensor) -> EyeMasks:
        """The masks for a face that stands differently: align() says how."""
        return EyeMasks(*(bent(mask, bends) for mask in self))


def _filled(outlines: Sequence[Outline]) -> torch.Tensor:
    """1 inside the outlines."""
    image = Image.new("L", (EYE_PART.width, EYE_PART.height))
    for outline in outlines:
        ImageDraw.Draw(image).polygon(list(outline), fill=255)
    return torch.tensor(np.array(image), device=DEVICE).float()[None, None] / 255


@functools.cache
def masks() -> EyeMasks:
    """The masks for a face that stands as in the first picture of the idle."""
    inside = _filled(EYE_ZONES)
    smaller = -functional.max_pool2d(-inside, 15, 1, 7)
    zone = (blur(smaller, 3.5) * inside).clamp(0, 1)
    eyes = blur(_filled(EYES), 3)
    x, y = grid()
    face = ((x > 85) & (x < 510) & (y > 15) & (y < 245)).float()[None, None]
    around = face * (1 - functional.max_pool2d(inside, 9, 1, 4)) * (0.25 + blur(inside, 25))
    return EyeMasks(zone, eyes, around)

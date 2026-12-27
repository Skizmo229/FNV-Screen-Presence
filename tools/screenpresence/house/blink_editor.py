# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Puts one of his own blinks into a video, or takes one out.

A blink must change nothing but his eyes, his eyebrows and the creases right around them. So the pictures of a blink
can't just be copied, because in a real one his whole head moves along:

    1. every picture of the blink is bent back until his face stands where it stood before the blink (blinks.py),
    2. it is bent to the face it goes on, so that his lids and brows there go on in it,
    3. it only shows inside EYE_ZONES, and there only where the blink itself changes something. Outside, not one pixel
       differs.

Pictures are tensors (blue, green, red, unused x height x width) of 1728 x 1080 and are changed in place.
"""
from __future__ import annotations

from collections.abc import Sequence
from pathlib import Path

import numpy as np
import torch

from .bending import EYE_PART, STRAIGHT_TERMS, align, bent, blur, combined, difference
from .blinks import AROUND, GREEN, Blink, changes, read_library
from .eye_masks import EyeMasks, masks

QUICK_PENALTY = 5           # a slow blink is taken unless a quick one fits so much better
FITTING_NET = (7, 12)       # knots, for laying one pair of eyes exactly on another
CHOSEN = 5                  # so many blinks are compared closely

Frames = Sequence[torch.Tensor]


def eye_part(frame: torch.Tensor) -> torch.Tensor:
    """The part of a picture around his eyes, without the unused fourth colour; writing to it changes the picture."""
    top, left, height, width = EYE_PART
    return frame[:3, top:top + height, left:left + width]


class BlinkEditor:
    """Knows his blinks, in the colours of a tint table."""

    def __init__(self, table: Path) -> None:
        self._library = read_library(table)

    def places(self, face: torch.Tensor) -> EyeMasks:
        """Where the zone, the eyes and the face around them are in this picture (1 x 1 x height x width)."""
        return masks().moved(align(self._library.idle_face, face, masks().face, terms=STRAIGHT_TERMS))

    def choose(self, frame: torch.Tensor) -> list[Blink]:
        """The blinks that begin with eyes most like those in this picture, the best first."""
        face = eye_part(frame)[None, GREEN]
        places = self.places(face)
        blinks = self._library.blinks
        firsts = torch.cat([blink.pictures[:1, GREEN] for blink in blinks])
        penalties = np.array([0 if blink.is_slow else QUICK_PENALTY for blink in blinks])
        where = places.around + places.zone
        roughly = bent(firsts, align(firsts, face, where, terms=STRAIGHT_TERMS))
        best = np.argsort(difference(roughly, face, places.open_eyes) + penalties)[:CHOSEN]
        firsts = firsts[torch.tensor(best.copy(), device=firsts.device)]
        closely = bent(firsts, align(firsts, face, where, net=FITTING_NET))
        off = difference(closely, face, places.open_eyes)
        return [blinks[best[index]] for index in np.argsort(off + penalties[best])]

    def put(self, frames: Frames, at: int, blink: Blink) -> float:
        """Puts a blink over the pictures from number `at` on; after the last one it goes on with the first.

        Returns how much his open eyes there differ from the blink's before and after it, in steps of brightness.
        """
        count = len(blink)
        chosen = [frames[(at + index) % len(frames)] for index in range(count)]
        faces = torch.stack([eye_part(frame) for frame in chosen])
        grey = faces[:, GREEN]
        places = self.places(grey[:1])
        where = places.around + places.zone
        to_first = align(grey[:1].expand(count, -1, -1, -1), grey, places.around)
        last = bent(grey[-1:], align(grey[-1:], grey[:1], places.around), "bicubic")    # standing like the first one
        begin = align(blink.pictures[:1, GREEN], grey[:1], where, net=FITTING_NET)
        end = align(blink.still[-1:], last, where, net=FITTING_NET, start=begin)
        off = difference(bent(blink.pictures[:1, GREEN], begin), grey[:1], places.open_eyes)
        off += difference(bent(blink.still[-1:], end), last, places.open_eyes)
        for index in range(count):
            share = index / (count - 1)
            here = to_first[index:index + 1]
            fitted = combined(here, begin + (end - begin) * share)
            now = bent(blink.pictures[index:index + 1], combined(fitted, blink.back[index:index + 1]), "bicubic")
            open_first = bent(blink.pictures[:1], combined(here, begin))
            open_last = bent(blink.pictures[-1:], combined(combined(here, end), blink.back[-1:]))
            open_eyes = open_first * (1 - share) + open_last * share
            face = faces[index:index + 1]
            # The light may differ: how much, his skin between and around the eyes tells
            skin = (1 - bent(places.eyes, here)).clamp(0, 1)
            light = blur((face - open_eyes) * skin, 14) / blur(skin, 14).clamp_min(0.05)
            strength = min(1.0, (index + 0.5) / AROUND, (count - index - 0.5) / AROUND)
            amount = bent(places.zone, here) * bent(blink.where, combined(here, begin)) * strength
            eye_part(chosen[index]).copy_((face + (now + light - face) * amount)[0])
        return max(off)

    def keep_open(self, frames: Frames, first: int, last: int) -> None:
        """Takes a blink out of these pictures: his eyes stay as in the first of them, and then as in the last."""
        count = last - first + 1
        faces = torch.stack([eye_part(frames[index]) for index in range(first, last + 1)])
        grey = faces[:, GREEN]
        places = self.places(grey[:1])
        to_first = align(grey[:1].expand(count, -1, -1, -1), grey, places.around)
        to_last = align(grey[-1:].expand(count, -1, -1, -1), grey, places.around)
        still = bent(grey, align(grey, grey[:1], places.around), "bicubic")
        where = bent(places.zone, to_first) * bent(changes(still), to_first)
        for index in range(count):
            share = min(1.0, max(0.0, (index - count / 2) / 3 + 0.5))
            begin = bent(faces[:1], to_first[index:index + 1], "bicubic")
            end = bent(faces[-1:], to_last[index:index + 1], "bicubic")
            eyes = begin * (1 - share) + end * share
            face = faces[index:index + 1]
            changed = face + (eyes - face) * where[index:index + 1]
            eye_part(frames[first + index]).copy_(changed[0])

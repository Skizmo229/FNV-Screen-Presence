# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Makes his short rests after a line lively: he blinks in every one of them, and his head never stands quite still.

What the generator leaves behind a line is about two seconds of him looking at the viewer, mostly without a blink, and
without any movement of his head, which it only moves with the voice. A wait made from it is three rounds of those two
seconds, with real blinks of his from other moments put over his eyes (blink_editor.py) and a gentle sway (sway.py).

Everything that is left to chance hangs on the line's name, so the same wait is made every time.
"""
from __future__ import annotations

import hashlib
from collections.abc import Iterator, Sequence
from pathlib import Path

import numpy as np
import torch
import torch.nn.functional as functional

from . import folders
from .bending import DEVICE
from .blink_editor import BlinkEditor
from .eyes import REACH_X, REACH_Y, read_pictures, usual_face
from .screens import HOUSE
from .sway import Sway, lively_moves
from .video import BYTES_PER_PIXEL

ROUNDS = 3                      # a wait is this many times what the generator left
FIRST_BLINK_S = (0.9, 1.7)      # between these times after the wait began
NEXT_BLINK_S = (2.3, 3.2)       # ... and after the last blink
BLINK_PICTURES = 23             # room for the longest blink
CLEAR_PICTURES = 19             # so long his eyes must be open in the film where a blink is put
SHUT = 0.72                     # his openness in the middle of a blink is below this ...
OPEN = 0.84                     # ... and with open eyes above this
CLOSING = 0.06                  # so much less than at their widest: they are shut, or on the way there
NEAR_SEAM = 12                  # pictures: a blink that begins so close to a seam between two rounds moves onto it
BEFORE_SEAM = 2                 # ... and begins so many pictures before it
LATER_S = 0.04                  # where a blink can't be, it is tried this much later
MOST_GAP = 2                    # pictures between two parts of the same blink
IDLE_PICTURES = 600             # so much of the idle is read to see his open eyes


class OpennessMeter:
    """eyes.openness() for many pictures at once, on the graphics card."""

    def __init__(self) -> None:
        self._places = HOUSE.eyes
        usual = usual_face(read_pictures(folders.idle(), IDLE_PICTURES, self._places))
        high, wide = self._places.eye_height, self._places.eye_width
        self._eyes = [
            torch.tensor(usual[top:top + high, left:left + wide], device=DEVICE) for top, left in self._places.corners
        ]

    def measure(self, pictures: torch.Tensor) -> np.ndarray:
        """How open his eyes are in small grey pictures (pictures x height x width): 1 = as in the idle."""
        total = 0
        for (top, left), eye in zip(self._places.corners, self._eyes):
            rows = slice(top - REACH_Y, top + REACH_Y + self._places.eye_height)
            columns = slice(left - REACH_X, left + REACH_X + self._places.eye_width)
            area = pictures[:, None, rows, columns]
            pattern, ones = eye - eye.mean(), torch.ones_like(eye)[None, None]
            sums, squares = functional.conv2d(area, ones), functional.conv2d(area * area, ones)
            spread = (squares - sums * sums / pattern.numel()).clamp_min(1e-3)
            match = functional.conv2d(area, pattern[None, None])
            total = total + (match / torch.sqrt(spread * (pattern * pattern).sum())).amax((1, 2, 3))
        return (total / len(self._eyes)).cpu().numpy()


class _Rounds(Sequence):
    """The pictures of a rest, several rounds of them, as tensors that are made when they are asked for."""

    def __init__(self, one_round: np.ndarray, count: int) -> None:
        self._round = one_round
        self._count = count
        self._frames: dict[int, torch.Tensor] = {}

    def __len__(self) -> int:
        return self._count

    def __getitem__(self, index: int) -> torch.Tensor:
        if index not in self._frames:
            picture = self._round[index % len(self._round)].copy()
            self._frames[index] = torch.tensor(picture, device=DEVICE).float().permute(2, 0, 1)
        return self._frames[index]

    def take_out(self, index: int) -> bytes:
        """A finished picture as raw BGRX; its memory is freed."""
        frame = self[index]
        del self._frames[index]
        return frame.round().clamp(0, 255).byte().permute(1, 2, 0).contiguous().cpu().numpy().tobytes()


class Wait:
    """A wait: `blinks` says when he blinks in it, pictures() gives its pictures one by one."""

    def __init__(self, frames: _Rounds, sway: Sway, blinks: list[str]) -> None:
        self._frames = frames
        self._sway = sway
        self.blinks = blinks

    def pictures(self) -> Iterator[bytes]:
        """The pictures as raw BGRX; they can only be taken once."""
        for index in range(len(self._frames)):
            yield self._sway.bend(self._frames.take_out(index), index)


class WaitMaker:
    """Makes waits for clips in the colours of a tint table."""

    def __init__(self, table: Path) -> None:
        self._editor = BlinkEditor(table)
        self._meter = OpennessMeter()

    def make(self, rest: bytes, width: int, height: int, fps: float, line: str) -> Wait:
        """The wait after a line. rest: one round, a loop of raw BGRX pictures.

        If he blinks in it by himself, that blink stays, but not in every round, or he would blink like a clock.
        """
        one_round = np.frombuffer(rest, np.uint8).reshape(-1, height, width, BYTES_PER_PIXEL)
        rng = np.random.default_rng(int(hashlib.md5(line.encode()).hexdigest()[:8], 16))
        count = len(one_round) * ROUNDS
        frames = _Rounds(one_round, count)
        openness = self._measure(one_round)
        shut_below = min(OPEN, openness.max() - CLOSING)
        closing = {index for index in range(len(one_round)) if openness[index] < shut_below}
        if openness.min() < SHUT and openness.max() > OPEN:
            blinks = self._thin_out(frames, closing, int(openness.argmin()), len(one_round), fps)
        else:
            blinks = self._add_blinks(frames, closing, len(one_round), fps, rng)
        moves = lively_moves(count, fps, int(rng.integers(1 << 30)))
        return Wait(frames, Sway(width, height, moves), blinks)

    def _measure(self, one_round: np.ndarray) -> np.ndarray:
        """How open his eyes are in each picture."""
        shrink = one_round.shape[1] // HOUSE.eyes.height
        small = [
            functional.avg_pool2d(
                torch.tensor(picture[None, ..., :3].copy(), device=DEVICE).float().permute(0, 3, 1, 2), shrink
            ).mean(1)
            for picture in one_round
        ]
        return self._meter.measure(torch.cat(small))

    def _thin_out(self, frames: _Rounds, closing: set[int], middle: int, length: int, fps: float) -> list[str]:
        """Leaves one blink of his own in the first round and one in the last; elsewhere his eyes stay open.

        middle: the picture of a round in which they are most shut; length: of a round.
        """
        spells: list[list[int]] = []            # [first, last] picture of each time his eyes are shut
        for index in (index for index in range(len(frames)) if index % length in closing):
            if spells and index - spells[-1][1] <= MOST_GAP:
                spells[-1][1] = index
            else:
                spells.append([index, index])
        kept = [middle, middle + (ROUNDS - 1) * length]
        blinks = []
        for first, last in spells:
            own = next((index for index in kept if first <= index <= last), None)
            if own is not None:
                blinks.append(f"{own / fps:.1f} s (his own)")
                continue
            first, last = first - 2, min(last + 2, len(frames) - 1)
            if first >= 0:                      # else this is how his line ends
                self._editor.keep_open(frames, first, last)
        return blinks

    def _add_blinks(
        self, frames: _Rounds, closing: set[int], length: int, fps: float, rng: np.random.Generator
    ) -> list[str]:
        """Puts blinks into a rest that has none of its own."""
        fitting = self._editor.choose(frames[round(FIRST_BLINK_S[0] * fps)])

        def is_clear(at: int) -> bool:
            """Whether he doesn't half shut his eyes by himself while a blink from here on would last."""
            if len(closing) >= length // 2:
                return True                     # they look half shut all the time: it is only how he looks here
            return not any((at + index) % length in closing for index in range(-1, CLEAR_PICTURES))

        blinks: list[str] = []
        time_s = rng.uniform(*FIRST_BLINK_S)
        while time_s * fps + BLINK_PICTURES < len(frames):
            at = round(time_s * fps)
            # At a seam between two rounds one pose turns into another, and shut eyes hide that.
            past_seam = (at + NEAR_SEAM) % length - NEAR_SEAM
            on_seam = at - past_seam - BEFORE_SEAM
            if past_seam <= NEAR_SEAM < at and is_clear(on_seam):
                at = on_seam
            if not is_clear(at):
                time_s += LATER_S
                continue
            blink = fitting[len(blinks) % 2]
            off = self._editor.put(frames, at, blink)
            blinks.append(f"{at / fps:.1f} s ({blink.name}, off by {off:.1f})")
            time_s = at / fps + rng.uniform(*NEXT_BLINK_S)
        return blinks

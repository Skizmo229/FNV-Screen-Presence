# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""A gentle sway of his head, and breathing, for stretches in which he only waits.

The generator moves his head with the voice. Without a voice it doesn't move at all, and he looks like a photo with
moving eyes. Here every picture is bent by a few pixels: his head leans and turns slowly on the neck, his shoulders rise
and fall. Every movement repeats exactly over the length of the loop.
"""
from __future__ import annotations

import numpy as np
import torch

# All lengths are pixels of a picture of 1728 x 1080
PICTURE_WIDTH = 1728
NECK_X, NECK_Y = 845, 880   # he leans around this point
CROWN_Y = 60                # the top of his head
FACE_X, FACE_Y = 840, 560   # what turns towards the viewer or away
FACE_WIDTH, FACE_HEIGHT = 190, 260
SIDE_FADE = 350             # from the left and right edge on, the movement grows until here

LEAN = 8.0                  # the most that the top of his head goes sideways
TURN = 4.5                  # ... his nose sideways
NOD = 3.5                   # ... his nose up or down
BREATH = 3.0                # ... his shoulders
WHOLE_HEAD = 0.6            # how much of a turn or a nod his whole head makes along with his face
BREATH_S = 4.2

# When he talks calmly his head moves 11 to 13 pixels a second and is never still for more than 2.2 s (stillness.py).
# With 2 to 4 pixels a second, and up to 4 s of stillness, he looks frozen.
SLOWEST, FASTEST = 5.5, 7.5     # pixels a second while he waits
CIRCLE = 3.0                    # he is still as long as he stays in a circle this wide
QUICKEST_WAVE_S = 1.9           # the shortest movement to and fro
MOST_SCALE = 1.15               # a slow way isn't made faster than this: he must not fidget
TRIES = 60

IDLE_SEED = 7


def longest_still(points: np.ndarray, circle: float = CIRCLE) -> int:
    """The longest stretch, in pictures, in which no point leaves such a circle. points: pictures x points x (x, y)."""
    longest = first = 0
    for last in range(len(points)):
        while np.linalg.norm(points[first:last + 1] - points[last], axis=2).max() > circle:
            first += 1
        longest = max(longest, last - first + 1)
    return longest


def _random_wave(time: np.ndarray, count: int, rng: np.random.Generator) -> np.ndarray:
    """A slow, irregular movement between -1 and 1 that is the same again after the loop: `count` waves together."""
    numbers = np.arange(1, count + 1)
    phases = rng.uniform(0, 2 * np.pi, count)
    strengths = rng.uniform(0.5, 1.3, count)
    waves = (
        np.sin(number * time + phase) * strength / number ** 0.55
        for number, phase, strength in zip(numbers, phases, strengths)
    )
    wave = sum(waves)
    return 2 * (wave - wave.min()) / (wave.max() - wave.min()) - 1


def lively_moves(count: int, fps: float, seed: int) -> np.ndarray:
    """How far he leans, turns, nods and breathes in each picture of a loop (4 x count): the liveliest of many ways.

    It begins at 0, so it can go on from any picture.
    """
    time = np.arange(count) / count * 2 * np.pi
    seconds = count / fps
    waves = max(2, round(seconds / QUICKEST_WAVE_S))
    breath = np.sin(max(1, round(seconds / BREATH_S)) * time)
    lift = -0.2 * BREATH * breath
    best_cost, best_moves = np.inf, None
    for attempt in range(TRIES):
        rng = np.random.default_rng([seed, attempt])
        lean, turn, nod = (_random_wave(time, waves, rng) for _ in range(3))
        # The top of his head, and his face as stillness.py sees it: about half of what only the face does
        crown = np.stack([LEAN * lean + WHOLE_HEAD * TURN * turn, WHOLE_HEAD * NOD * nod + lift], -1)
        face_x = 0.39 * LEAN * lean + (WHOLE_HEAD + 0.5) * TURN * turn
        face_y = (WHOLE_HEAD + 0.5) * NOD * nod + lift
        points = np.stack([crown, np.stack([face_x, face_y], -1)], 1)
        speed = np.linalg.norm(np.diff(points, axis=0), axis=2).max(1).mean() * fps
        scale = min(MOST_SCALE, FASTEST / speed)
        cost = longest_still(points * scale) / fps + 2 * max(0.0, SLOWEST - speed * scale)
        if cost < best_cost:
            best_cost, best_moves = cost, np.stack([lean, turn, nod, breath]) * scale
    return (best_moves - best_moves[:, :1]).astype(np.float32)


def _slow_wave(time: np.ndarray, seconds: float, shortest_s: float, rng: np.random.Generator) -> np.ndarray:
    """A slower and calmer movement than _random_wave()."""
    numbers = np.arange(1, max(2, round(seconds / shortest_s)) + 1)
    phases = rng.uniform(0, 2 * np.pi, len(numbers))
    wave = sum(np.sin(number * time + phase) / number ** 0.9 for number, phase in zip(numbers, phases))
    return wave / np.abs(wave).max()


def idle_moves(count: int, fps: float) -> np.ndarray:
    """The moves of the idle: lively ones that begin in the pose of the still picture.

    The still picture, which is also the texture of his screen before the plugin takes over, was made from an idle with
    calmer moves. Their first pose is worked out again here.
    """
    time = np.arange(count) / count * 2 * np.pi
    seconds = count / fps
    rng = np.random.default_rng(IDLE_SEED)
    calm = [_slow_wave(time, seconds, shortest_s, rng) for shortest_s in (4.5, 3.5, 3.5)]
    calm.append(np.sin(round(seconds / BREATH_S) * time))
    start = np.stack(calm).astype(np.float32)[:, :1]
    return lively_moves(count, fps, IDLE_SEED) + start


def _ramp(position: torch.Tensor, start: float, end: float) -> torch.Tensor:
    """0 at start, 1 at end, smooth in between."""
    share = ((position - start) / (end - start)).clamp(0, 1)
    return share * share * (3 - 2 * share)


class Sway:
    """Bends the pictures of a loop, one by one, as these moves say (4 x pictures: lean, turn, nod, breath)."""

    def __init__(self, width: int, height: int, moves: np.ndarray) -> None:
        self._width, self._height, self._moves = width, height, moves
        self._device = "cuda" if torch.cuda.is_available() else "cpu"
        scale = width / PICTURE_WIDTH
        rows = torch.arange(height, device=self._device) / scale
        columns = torch.arange(width, device=self._device) / scale
        y, x = torch.meshgrid(rows, columns, indexing="ij")
        # All of the head, fading out down the neck and towards the edges of the picture
        sides = _ramp(x, 0, SIDE_FADE) * _ramp(x, PICTURE_WIDTH, PICTURE_WIDTH - SIDE_FADE)
        head = _ramp(y, 980, 740) * (sides * _ramp(y, 0, 50))
        up = (NECK_Y - y) / (NECK_Y - CROWN_Y)              # 1 at the top of his head
        side = (x - NECK_X) / (NECK_Y - CROWN_Y)
        face = torch.exp(-((x - FACE_X) / FACE_WIDTH) ** 2 - ((y - FACE_Y) / FACE_HEIGHT) ** 2) * head
        chest = _ramp(y, 760, 960) * _ramp(x, 0, SIDE_FADE) * _ramp(x, PICTURE_WIDTH, PICTURE_WIDTH - SIDE_FADE)
        nothing = face * 0
        self._lean = torch.stack([up * head, side * head]) * LEAN * scale
        self._turn = torch.stack([face + WHOLE_HEAD * head, nothing]) * TURN * scale
        self._nod = torch.stack([nothing, face + WHOLE_HEAD * head]) * NOD * scale
        self._breath = torch.stack([nothing, -(chest + 0.4 * head)]) * BREATH / 2 * scale
        self._places = torch.stack([x * scale, y * scale])

    def bend(self, picture: bytes, index: int) -> bytes:
        """Picture number `index` of the loop, bent (raw BGRX)."""
        lean, turn, nod, breath = (float(move) for move in self._moves[:, index])
        shift = self._lean * lean + self._turn * turn + self._nod * nod + self._breath * breath
        places = self._places - shift
        x = (places[0] + 0.5) * 2 / self._width - 1
        y = (places[1] + 0.5) * 2 / self._height - 1
        pixels = torch.frombuffer(bytearray(picture), dtype=torch.uint8).to(self._device)
        pixels = pixels.view(self._height, self._width, 4).permute(2, 0, 1)[None].float()
        bent = torch.nn.functional.grid_sample(
            pixels, torch.stack([x, y], -1)[None], mode="bicubic", padding_mode="border", align_corners=False
        )
        return bent[0].round().clamp(0, 255).byte().permute(1, 2, 0).contiguous().cpu().numpy().tobytes()

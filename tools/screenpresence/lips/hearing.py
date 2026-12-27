# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The step `hear`: what the large speech model hears in every moment of a face's lines.

Only its first half is used, the encoder, which turns a recording into 1280 numbers every 0.02 s. They are taken at two
depths: at its end, and three quarters of the way, where they are still closer to the sound than to the words.

A voice that is much higher than those of the teachers is understood better if it is also played a little slower, and so
lower (--slower). `align` uses both.
"""
from __future__ import annotations

from typing import Any

import numpy as np

from ..faces.acting.character import Character
from ..faces.acting.lines import Line, read_lines
from . import speech_models, work_files
from .packages import need
from .sound_levels import moments_in

DEPTHS = (24, 32)           # layers of the encoder
DEPTH_SIZE = 1280           # numbers that each gives
SLOWER = 0.85               # speed

Features = dict[str, np.ndarray]


def _at_moments(heard: np.ndarray, count: int, speed: float) -> np.ndarray:
    """What was heard at another speed, at the moments of the recording itself."""
    places = np.clip((np.arange(count) + 0.5) / speed - 0.5, 0, len(heard) - 1)
    before = np.floor(places).astype(int)
    after = np.minimum(before + 1, len(heard) - 1)
    share = (places - before)[:, None]
    return heard[before] * (1 - share) + heard[after] * share


def _hear_line(encoder: Any, line: Line, speed: float) -> np.ndarray:
    """What the encoder hears in a line: [moment, number]."""
    torch = need("torch")
    layers = encoder(
        speech_models.mel_spectrum(line, speech_models.LARGE, speed), output_hidden_states=True
    ).hidden_states
    count = moments_in(line)
    heard = torch.cat([layers[depth][0] for depth in DEPTHS], 1).float()
    heard = heard[:int(np.ceil(count / speed)) + 1].cpu().numpy()
    if speed != 1:
        heard = _at_moments(heard, count, speed)
    if len(heard) < count:
        heard = np.pad(heard, ((0, count - len(heard)), (0, 0)), "edge")
    return heard[:count].astype(np.float16)


def hear(character: Character, slower: bool = False) -> None:
    """Writes heard_<face>.npz, or the one with the slower recordings."""
    torch = need("torch")
    encoder = speech_models.load(speech_models.LARGE).model.encoder
    with torch.no_grad():
        heard = {
            line.id: _hear_line(encoder, line, SLOWER if slower else 1) for line in read_lines(character)
        }
    path = work_files.heard_file(character, slower)
    np.savez(path, **heard)
    print(f"{path}: {len(heard)} lines, {sum(map(len, heard.values()))} moments")


def read_heard(character: Character, slower: bool = False) -> Features:
    """What was heard, with every number brought to the same average and spread, so that voices can be compared."""
    path = work_files.existing(work_files.heard_file(character, slower), f"hear {character.name}")
    with np.load(path) as file:
        heard = {line_id: file[line_id].astype(np.float32) for line_id in file.files}
    every = np.concatenate(list(heard.values()))
    mean, spread = every.mean(0), every.std(0) + 1e-3
    return {line_id: ((numbers - mean) / spread).astype(np.float16) for line_id, numbers in heard.items()}

# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Does the player cry out in a recording? Looks for the game's own sounds of the player being hit or dying.

A shot in which something blows up must not have them. Only what comes after the last word is searched: a short cry
looks like a piece of speech.
"""
from __future__ import annotations

from collections.abc import Sequence
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import NamedTuple

import numpy as np

from . import folders, voices
from .places import NEW_VEGAS, VOICES
from .takes import read_take

# The form ids in the names of the voice files: when the player is hit, and when they die.
HIT = (
    "00041e64", "00041e65", "00041e66", "00041e67", "00041e6a", "00041e6b", "00041e6c", "00041e6d",
    "00041e6e", "00041e6f", "00041e70", "00041e71", "00041e72", "00041e73", "00041e74", "00041e75",
)
DEATH = ("00053bf9", "00053bfa", "00053bfb", "00053bfd", "00053bfe")
PLAYER_VOICES = ("Female", "Male")
IS_A_CRY = 0.6                      # so sure voices.find has to be
QUIET = 0.05                        # below this share of its loudest moment a sound has not begun yet
AFTER_LAST_WORD_S = 0.05
BEST_SHOWN = 4
AT_ONCE = 4


class Found(NamedTuple):
    """What looks most like a cry: how sure that is, which one, and when."""

    sure: float
    cry: str
    at_s: float


def _fetch_cries() -> dict[str, np.ndarray]:
    """{what it is: the sound itself, without the silence around it}"""
    cries = {}
    for who in PLAYER_VOICES:
        start = f"{VOICES}{NEW_VEGAS}\\PlayerVoice{who}\\genericplayer"
        paths = {
            f"{start}_{what}_{form_id}_1.ogg": f"{who.lower()} {what} {form_id[-2:]}"
            for what, form_ids in (("hit", HIT), ("death", DEATH)) for form_id in form_ids
        }
        folder = folders.voices() / who.lower()     # both voices have files of the same names
        for path, file in voices.fetch(paths, folder).items():
            cries[paths[path]] = _without_silence(voices.samples(file))
    return cries


def _without_silence(sound: np.ndarray) -> np.ndarray:
    """From the first to the last moment at which something is heard."""
    loud = np.flatnonzero(np.abs(sound) > QUIET * np.abs(sound).max())
    return sound[loud[0]:loud[-1] + 1]


def _look_in(recording: Path, cries: dict[str, np.ndarray]) -> list[Found]:
    """What in a recording looks most like a cry."""
    sound = voices.samples(recording)
    begin_s = 0.0
    notes = recording.with_suffix(".json")
    if notes.exists():
        last = read_take(notes).voices[-1]
        begin_s = last.at_s + last.seconds + AFTER_LAST_WORD_S
        sound = sound[int(begin_s * voices.RATE):]
    found = []
    for name, cry in cries.items():
        at_s, sure = voices.find(sound, cry)
        found.append(Found(round(sure, 2), name, round(at_s + begin_s, 2)))
    return sorted(found, reverse=True)[:BEST_SHOWN]


def main(recordings: Sequence[Path]) -> None:
    """Says for each recording whether the player cries out in it."""
    cries = _fetch_cries()
    with ThreadPoolExecutor(AT_ONCE) as pool:
        for recording, found in zip(recordings, pool.map(lambda file: _look_in(file, cries), recordings)):
            verdict = "CRIES OUT" if found[0].sure > IS_A_CRY else "quiet"
            print(recording.name, verdict, *(f"{cry} {sure} at {at_s} s," for sure, cry, at_s in found))

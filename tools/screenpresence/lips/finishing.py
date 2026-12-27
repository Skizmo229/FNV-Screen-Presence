# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The step `finish`: puts the edges of the fitted sounds right, and writes sounds.json.

- The detector takes the start and the end of a p, b or m for the whole sound, while the lips are already open. The open
  part goes to the vowel beside it.
- A vowel before a silence seems to end too early: the detector gives up while the voice is still fading.

Lines in sounds_by_hand.json aren't written: their sounds are already as they should be.
"""
from __future__ import annotations

import numpy as np

from ..faces.acting.character import Character
from ..faces.acting.lines import Line, read_lines
from ..faces.acting.script import NOISE, Sound, read_sounds
from ..json_files import write_json
from . import work_files
from .lexicon import VOWELS
from .sound_levels import FINE_SECONDS, brightness_db, envelope_db

LIPS_MEET = ("P", "B", "M")
OPEN_SOUNDS = (*VOWELS, "L", "R")

SHORTEST_CLOSURE = 6            # of FINE_SECONDS: shorter ones are left as they are
OPEN_WITHIN_DB = 6              # lips are open while the sound is at most this far below the brightest nearby
CLEARLY_OPEN_DB = 4             # and at least this much brighter than where they are shut
NEARBY = 35                     # of FINE_SECONDS, to each side
TOUCHING_SECONDS = 0.011        # sounds that are not further apart follow each other directly

LONGEST_TAIL, SHORTEST_TAIL = 14, 3     # of FINE_SECONDS that a vowel gets longer
TAIL_RANGE_DB = 13              # the voice has faded when it's this far below the vowel
ROOM_FOR_TAIL_SECONDS = 0.06    # of silence behind the vowel
SPACE_AFTER_TAIL_SECONDS = 0.03


def _fine(seconds: float) -> int:
    """A time on the grid of FINE_SECONDS."""
    return round(seconds / FINE_SECONDS)


def _open_edges(below: np.ndarray, vowel_before: bool, vowel_behind: bool) -> tuple[int, int]:
    """(first, last + 1) of the part of a closure in which the lips are really shut. below: dB below the brightest."""
    first, last = 0, len(below)
    is_open = below < OPEN_WITHIN_DB

    def clearly_open(index: int) -> bool:
        """Whether much more sound comes out here than where the lips are shut."""
        return bool(is_open[index] and below[index] < below[first:last].max() - CLEARLY_OPEN_DB)

    while vowel_before and last - first > SHORTEST_CLOSURE and clearly_open(first):
        first += 1
    while vowel_behind and last - first > SHORTEST_CLOSURE and clearly_open(last - 1):
        last -= 1
    return first, last


def trim_closures(line: Line, sounds: list[Sound]) -> list[Sound]:
    """The sounds with every p, b and m only as long as the lips are shut."""
    brightness = brightness_db(line)
    trimmed = list(sounds)
    for index in range(len(trimmed)):
        sound = trimmed[index]
        if sound.name not in LIPS_MEET or sound.end - sound.start <= SHORTEST_CLOSURE * FINE_SECONDS + 0.001:
            continue
        start, end = _fine(sound.start), _fine(sound.end)
        brightest = np.percentile(brightness[max(0, start - NEARBY):end + NEARBY], 90)
        below = brightest - brightness[start + 1:end + 1]
        before = trimmed[index - 1] if index else None
        behind = trimmed[index + 1] if index + 1 < len(trimmed) else None
        vowel_before = bool(
            before and before.name in OPEN_SOUNDS and before.end >= sound.start - TOUCHING_SECONDS
        )
        vowel_behind = bool(
            behind and behind.name in OPEN_SOUNDS and behind.start <= sound.end + TOUCHING_SECONDS
        )
        first, last = _open_edges(below, vowel_before, vowel_behind)
        new_start = round(sound.start + first * FINE_SECONDS, 2)
        new_end = round(sound.end - (len(below) - last) * FINE_SECONDS, 2)
        trimmed[index] = sound._replace(start=new_start, end=new_end)
        if new_start != sound.start:
            trimmed[index - 1] = before._replace(end=new_start)
        if new_end != sound.end:
            trimmed[index + 1] = behind._replace(start=new_end)
    return trimmed


def lengthen_last_vowels(line: Line, sounds: list[Sound]) -> list[Sound]:
    """The sounds with every vowel before a silence as long as the voice can be heard."""
    envelope = envelope_db(line)
    longer = list(sounds)
    for index, sound in enumerate(longer):
        next_start = longer[index + 1].start if index + 1 < len(longer) else np.inf
        if sound.name not in (*OPEN_SOUNDS, NOISE) or next_start - sound.end < ROOM_FOR_TAIL_SECONDS:
            continue
        end = tail_end = _fine(sound.end)
        loudest = np.percentile(envelope[_fine(sound.start):end + 1], 80)
        while (
            tail_end < min(len(envelope), end + LONGEST_TAIL)
            and envelope[tail_end] > loudest - TAIL_RANGE_DB
            and tail_end * FINE_SECONDS < next_start - SPACE_AFTER_TAIL_SECONDS
        ):
            tail_end += 1
        if tail_end - end >= SHORTEST_TAIL:
            longer[index] = sound._replace(end=round(tail_end * FINE_SECONDS, 2))
    return longer


def finish(character: Character) -> None:
    """Writes the face's sounds.json, in the workspace."""
    aligned = work_files.aligned_sounds(character)
    by_hand = read_sounds(character.workspace_folder / "sounds_by_hand.json")
    finished = {
        line.id: lengthen_last_vowels(line, trim_closures(line, aligned[line.id]))
        for line in read_lines(character)
        if line.id not in by_hand
    }
    path = character.workspace_folder / "sounds.json"
    write_json(path, finished)
    print(f"{path}: {len(finished)} lines")

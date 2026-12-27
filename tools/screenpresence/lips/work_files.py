# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The files that the steps hand to each other: the lips folder of the workspace. All of them can be made again.

    models/<name>           a speech model in Hugging Face's format, if it isn't to come from their hub
    heard_<face>.npz        hear:    {line: what the model hears, for every moment}
    located_<face>.json     locate:  {model: {line: [start of each word of the script, ...]}}
    aligned_<face>.json     align:   {line: [[from, to, sound, word number], ...]}
    likely_<face>.npz       align:   {line: log-probability of each sound for every moment}, and how common each is
    repairs_<face>.json     repair:  {line: [[first drawing, last drawing + 1, why], ...]}
"""
from __future__ import annotations

from pathlib import Path

import numpy as np

from .. import config
from ..faces.acting.character import Character
from ..faces.acting.script import Sound, read_sounds

PRIOR = "prior"         # the entry of likely_<face>.npz that says how common each sound is


class MissingStep(RuntimeError):
    """A step needs the result of one that wasn't run. The message says which."""


def folder() -> Path:
    """The lips folder of the workspace; it is made if there is none."""
    path = config.workspace() / "lips"
    path.mkdir(exist_ok=True)
    return path


def existing(path: Path, step: str) -> Path:
    """The path, or an error that says which step makes this file."""
    if not path.exists():
        raise MissingStep(f"{path.name} is missing: run python tools/sp.py lips {step} first")
    return path


def heard_file(character: Character, slower: bool = False) -> Path:
    """What the model hears in a face's lines; slower: when they are played slower and lower."""
    return folder() / f"heard_{character.name}{'_slower' if slower else ''}.npz"


def located_file(character: Character) -> Path:
    """Where each word of the script is."""
    return folder() / f"located_{character.name}.json"


def aligned_file(character: Character) -> Path:
    """Every sound as `align` fitted it."""
    return folder() / f"aligned_{character.name}.json"


def likely_file(character: Character) -> Path:
    """How likely each sound is in every moment."""
    return folder() / f"likely_{character.name}.npz"


def repairs_file(character: Character) -> Path:
    """Where `repair` changed the mouth, and why."""
    return folder() / f"repairs_{character.name}.json"


def aligned_sounds(character: Character) -> dict[str, list[Sound]]:
    """The result of `align`."""
    return read_sounds(existing(aligned_file(character), f"align {character.name}"))


class Likely:
    """The result of `align`'s detector: how likely each sound is in every moment of a line."""

    def __init__(self, character: Character) -> None:
        self._file = np.load(existing(likely_file(character), f"align {character.name}"))
        self.prior: np.ndarray = self._file[PRIOR]

    def logarithm(self, line_id: str) -> np.ndarray:
        """The logarithm of the probabilities: [moment, sound]."""
        return self._file[line_id].astype(float)

    def probability(self, line_id: str) -> np.ndarray:
        """The probabilities: [moment, sound]."""
        return np.exp(self.logarithm(line_id))

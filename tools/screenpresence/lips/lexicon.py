# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The words of the script in sounds: a reader for data/faces/<name>/lexicon.txt."""
from __future__ import annotations

import functools
import re

from ..faces.acting.character import Character
from ..faces.characters import CHARACTERS, SPEAKING

SILENCE = "sil"
VOWELS = ("AA", "AE", "AH", "AO", "AW", "AY", "EH", "ER", "EY", "IH", "IY", "OW", "OY", "UH", "UW")
VOICELESS = ("P", "T", "K", "F", "S", "SH", "CH", "TH")             # no voice at all in these
SOFT = ("B", "D", "G", "V", "Z", "ZH", "JH", "DH", "HH")            # the voice gets quieter

Lexicon = dict[str, list[str]]


def script_key(word: str) -> str:
    """A word of the script as lexicon.txt writes it."""
    return re.sub(r"[^a-z0-9']", "", word.lower().replace("\u2019", "'")).strip("'")


@functools.lru_cache(None)
def _own_words(name: str) -> Lexicon:
    """The entries of one face's lexicon.txt."""
    words = {}
    for row in (CHARACTERS[name].data_folder / "lexicon.txt").read_text(encoding="utf-8").splitlines():
        if row.startswith("#"):
            continue
        for entry in row.split(";"):
            word, *sounds = entry.split() or [""]
            if word:
                words[word] = sounds
    return words


def read_lexicon(character: Character) -> Lexicon:
    """How a face says its words. Its own list comes after those of the faces it builds on, and overrides them."""
    if character.listening is None:
        raise ValueError(f"{character.name} doesn't speak")
    words: Lexicon = {}
    for name in (*character.listening.lexicons, character.name):
        words.update(_own_words(name))
    return words


@functools.lru_cache(1)
def all_sounds() -> tuple[str, ...]:
    """What a detector can tell apart: silence, and every sound of any face's lexicon."""
    sounds = {sound for name in SPEAKING for pronunciation in _own_words(name).values() for sound in pronunciation}
    return (SILENCE, *sorted(sounds))

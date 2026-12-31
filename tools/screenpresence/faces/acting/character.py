# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""What the acting and the listening tools need to know about a face.

A Character only describes. The functions of this package take one and do the same for every face; the differences
between the faces are fields here, and the descriptions are in screenpresence.faces.characters.
"""
from __future__ import annotations

from collections.abc import Callable, Mapping
from dataclasses import dataclass, field
from pathlib import Path

from ... import config
from ...fnv.dialogue import VoiceSource
from .vocabulary import EyePose, Mood

SpeakerTest = Callable[[frozenset[str], str], bool]
"""Whether a face says a line: (editor ids of those the game's data gives it to, name of the voice file)."""


def everything(_speakers: frozenset[str], _voice_file: str) -> bool:
    """The SpeakerTest of a robot that shares its voice folder with nobody."""
    return True


@dataclass(frozen=True)
class UnscriptedLaugh:
    """A laugh that the script doesn't mention: before which word (counted from 0), and its entry in the lexicon."""

    before_word: int
    sounds_like: str


@dataclass(frozen=True)
class Listening:
    """What screenpresence.lips needs to find the words and sounds of a voice."""

    prompt: str                         # names and slang that the speech recognition should expect
    lexicons: tuple[str, ...] = ()      # faces whose lexicon.txt is read before this one's own
    laughs: Mapping[str, UnscriptedLaugh] = field(default_factory=dict)     # by line id
    last_word_ends: Mapping[str, float] = field(default_factory=dict)       # {line id: seconds}, if a noise follows it


@dataclass(frozen=True, eq=False)
class Character:
    """One face. Two are the same only if they are the same object."""

    name: str                   # as on the command line, and its folder in data/faces
    face_file: str              # what the plugin loads
    eyes: Mapping[str, EyePose]

    # its lines
    voice: VoiceSource | None = None                    # None: it has no recordings
    other_voices: tuple[VoiceSource, ...] = ()          # of mods that let the same robot say more, or say it again
    says: SpeakerTest = everything
    spoken_as: Mapping[str, str] = field(default_factory=dict)      # parts of the script that are read out differently
    aliases: Mapping[str, str] = field(default_factory=dict)        # {voice file of another mod: the game's own}
    shares_script_of: Character | None = None           # its moods, words and sounds are used too
    has_words: bool = True                              # False: its recordings are noises; see noises.py

    # how it acts
    moods: Mapping[str, Mood] = field(default_factory=dict)
    calm_mood: str = ""                 # when nothing else is written
    mood_after_laugh: str = "happy"     # when a laugh at the end of a line can't be heard any more
    waits_smiling: bool = True          # written into the steps before the voice is there; the plugin doesn't draw them

    # Two rules that not all faces follow. The acting of a face that was judged good stays as it is, so a face keeps
    # the rule it was judged with; a new face uses the defaults.
    words_timed_by_sounds: bool = True  # False: by the speech recognition, which is less exact
    holds_glides: bool = True           # False: the second half of "oh", "eye" and "ow" ends too early

    listening: Listening | None = None
    workspace_name: str = ""            # its folder in the workspace's faces folder, if it isn't its name

    @property
    def data_folder(self) -> Path:
        """What was written by hand or found out for this face, without anything of the game's text."""
        return config.DATA / "faces" / self.name

    @property
    def workspace_folder(self) -> Path:
        """What can't be in the repository: transcripts in words and in sounds, the game's textures, approved lines."""
        return config.workspace() / "faces" / (self.workspace_name or self.name)

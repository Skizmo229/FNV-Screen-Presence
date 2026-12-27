# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""A face's lines, read from the game: what is said, the recording, and the game's lip file for it.

Several robots share a voice folder, so the game's dialogue records decide whose line a recording is. The recordings are
decoded with ffmpeg here, once, because everything that follows listens to them.
"""
from __future__ import annotations

import functools
import re
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path

import numpy as np

from ... import config
from ...ffmpeg import voice_samples
from ...fnv import bsa, dialogue
from .character import Character

SAMPLE_RATE = 16000     # of the decoded recordings: all that matters for speech, and what speech recognition expects
DECODERS = 4            # recordings decoded at the same time
NOT_SPOKEN = re.compile(r"\{[^}]*\}|\[[^\]]*\]|<[^>]*>")    # stage directions and sound names in the script
OWN_NUMBER = 0xFFFFFF   # the part of a form id that doesn't depend on the load order


@dataclass(frozen=True, eq=False)
class Line:
    """One recording and what belongs to it."""

    name: str           # the voice file, lower case, without its extension
    id: str             # the end of that name, as data/faces writes it: form id and number of the response
    text: str           # what the script says, without stage directions
    seconds: float
    ogg: bytes
    samples: np.ndarray     # the recording at SAMPLE_RATE, from -32768 to 32767
    lip: bytes | None       # the game's lip file; a few noises have none


def _lip_files(data_folder: Path, source: dialogue.VoiceSource) -> dict[str, bytes]:
    """The game's lip files for a voice, by the name of the voice file."""
    prefix = f"sound\\voice\\{source.folder}\\".lower()
    lips = {}
    for archive_name in source.archives:
        path = data_folder / archive_name
        if not path.exists():
            continue
        with bsa.Archive(path) as archive:
            for entry in archive.entries:
                lower = entry.path.lower()
                if lower.startswith(prefix) and lower.endswith(".lip"):
                    lips[lower.split("\\")[-1].removesuffix(".lip")] = archive.read(entry)
    return lips


def _spoken_text(character: Character, info: dialogue.Info, response: int) -> str:
    """What the script says for this response, as it is read out."""
    said = info.responses.get(response)
    text = NOT_SPOKEN.sub(" ", said.text if said else "")
    for written, spoken in character.spoken_as.items():
        text = text.replace(written, spoken)
    return text


@functools.lru_cache(None)
def read_lines(character: Character) -> tuple[Line, ...]:
    """Every line of a face, in the order of their file names. A face without recordings has none."""
    if character.voice is None:
        return ()
    data_folder = config.game_data()
    voices = dialogue.voice_files(data_folder, character.voice)
    plugin = (data_folder / character.voice.plugin).read_bytes()
    infos = dialogue.read_dialogue(plugin, {voice.formid for voice in voices}).infos
    speakers = {formid: dialogue.speakers_of(info) for formid, info in infos.items()}
    forms = dialogue.resolve_forms(plugin, set().union(*speakers.values()))
    lips = _lip_files(data_folder, character.voice)

    def is_own(voice: dialogue.VoiceFile) -> bool:
        """Whether the game's data gives this recording to somebody with this face."""
        if voice.formid not in infos:       # left over: nobody says it in the game
            return False
        names = frozenset(forms[formid].editor_id if formid in forms else "" for formid in speakers[voice.formid])
        return character.says(names, voice.file.lower())

    own = sorted((voice for voice in voices if is_own(voice)), key=lambda voice: voice.file.lower())
    with ThreadPoolExecutor(DECODERS) as pool:
        recordings = list(pool.map(lambda voice: voice_samples(voice.ogg, SAMPLE_RATE).astype(float), own))
    lines = []
    for voice, samples in zip(own, recordings):
        name = voice.file.lower().removesuffix(".ogg")
        line_id = f"{voice.formid & OWN_NUMBER:x}_{voice.response}"
        text = _spoken_text(character, infos[voice.formid], voice.response)
        lines.append(Line(name, line_id, text, voice.seconds, voice.ogg, samples, lips.get(name)))
    return tuple(lines)

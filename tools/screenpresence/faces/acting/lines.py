# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""A face's lines, read from the game: what is said, the recording, and the game's lip file for it.

Several robots share a voice folder, so the game's dialogue records decide whose line a recording is. The recordings are
decoded with ffmpeg here, once, because everything that follows listens to them.
"""
from __future__ import annotations

import functools
import re
from collections.abc import Iterable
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
OTHER_MODS = "other_mods"        # in the workspace: mods whose voices a face speaks, as they are installed
GAME_PLUGIN = "FalloutNV.esm"    # what the plugin file of a mod adds to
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
    source: dialogue.VoiceSource | None = None      # where it was read from


def data_folder_of(voice: dialogue.VoiceSource) -> Path:
    """The Data folder in which a voice and its plugin file are: the game's, or that of a mod in the workspace."""
    return config.workspace() / OTHER_MODS / voice.mod if voice.mod else config.game_data()


def dialogue_of(voice: dialogue.VoiceSource, wanted: Iterable[int]) -> dialogue.Dialogue:
    """The dialogue records with these form ids, and the topics and quests that they can belong to.

    A mod says lines in topics and quests of the game too. Its plugin file only has their numbers.
    """
    own = dialogue.read_dialogue((data_folder_of(voice) / voice.plugin).read_bytes(), wanted)
    if not voice.mod:
        return own
    game = dialogue.read_dialogue((config.game_data() / GAME_PLUGIN).read_bytes(), ())
    return dialogue.Dialogue({**game.topics, **own.topics}, {**game.quests, **own.quests}, own.infos)


def _lip_files(data_folder: Path, source: dialogue.VoiceSource) -> dict[str, bytes]:
    """The game's lip files for a voice, by the name of the voice file."""
    if not source.archives:
        folder = data_folder / "Sound" / "Voice" / source.folder
        return {path.stem.lower(): path.read_bytes() for path in folder.glob("*.lip")}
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
    """Every line of a face, voice by voice in the order of their file names. A face without recordings has none."""
    if character.voice is None:
        return ()
    lines = [line for source in (character.voice, *character.other_voices) for line in _read_voice(character, source)]
    if len({line.id for line in lines}) != len(lines):
        raise ValueError(f"{character.name}: two of the mods with this voice number their lines alike")
    return tuple(lines)


def _names_of(source: dialogue.VoiceSource, plugin: bytes, formids: set[int]) -> dict[int, dialogue.Form]:
    """Who these are. A mod gives lines to robots of the game too; its plugin file only has their numbers."""
    forms = dialogue.resolve_forms(plugin, formids)
    if source.mod:
        of_game = {formid for formid in formids - set(forms) if formid <= OWN_NUMBER}
        forms |= dialogue.resolve_forms((config.game_data() / GAME_PLUGIN).read_bytes(), of_game) if of_game else {}
    return forms


def _read_voice(character: Character, source: dialogue.VoiceSource) -> list[Line]:
    """The lines of a face among the recordings from one place, without those that are another line once more."""
    data_folder = data_folder_of(source)
    voices = dialogue.voice_files(data_folder, source)
    plugin = (data_folder / source.plugin).read_bytes()
    infos = dialogue.read_dialogue(plugin, {voice.formid for voice in voices}).infos
    speakers = {formid: dialogue.speakers_of(info) for formid, info in infos.items()}
    forms = _names_of(source, plugin, set().union(*speakers.values()))
    lips = _lip_files(data_folder, source)

    def is_own(voice: dialogue.VoiceFile) -> bool:
        """Whether the game's data gives this recording to somebody with this face."""
        if voice.formid not in infos:       # left over: nobody says it in the game
            return False
        if Path(voice.file).stem.lower() in character.aliases:
            return False
        names = frozenset(forms[formid].editor_id if formid in forms else "" for formid in speakers[voice.formid])
        return character.says(names, voice.file.lower())

    own = sorted((voice for voice in voices if is_own(voice)), key=lambda voice: voice.file.lower())
    with ThreadPoolExecutor(DECODERS) as pool:
        recordings = list(pool.map(lambda voice: voice_samples(voice.ogg, SAMPLE_RATE).astype(float), own))
    lines = []
    for voice, samples in zip(own, recordings):
        name = Path(voice.file).stem.lower()
        line_id = f"{voice.formid & OWN_NUMBER:x}_{voice.response}"
        text = _spoken_text(character, infos[voice.formid], voice.response)
        lines.append(Line(name, line_id, text, voice.seconds, voice.ogg, samples, lips.get(name), source))
    return lines

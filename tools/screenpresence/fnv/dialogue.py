# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Voice files joined to the lines of dialogue they belong to.

The name of a voice file ends with the form id of its dialogue record (an INFO) and the number of the response in it.
voice_files() reads somebody's recordings from the archives, read_dialogue() the records from the plugin file.
"""
from __future__ import annotations

import re
import struct
from collections.abc import Iterable
from dataclasses import dataclass, field
from pathlib import Path
from typing import NamedTuple

from . import bsa, esm

VOICE_FILE_NAME = re.compile(r"_([0-9a-f]{8})_(\d+)\.(?:ogg|wav)$")
EMOTIONS = ("Neutral", "Anger", "Disgust", "Fear", "Sad", "Happy", "Surprise", "Pained")
TOPIC_TYPES = ("Topic", "Conversation", "Combat", "Persuasion", "Detection", "Service", "Miscellaneous", "Radio")
GET_IS_ID, GET_IS_REFERENCE = 72, 136   # condition functions that say who speaks
EQUAL, NOT_EQUAL = 0, 1                 # how a condition compares
TOPIC_CHILDREN = 7                      # the kind of group that holds a topic's INFO records
FORMS_OF_A_PLUGIN = 0x01000000          # so many form ids each plugin file has for records of its own
STAGE_DIRECTION = re.compile(r"\{([^}]*)\}")
PLACED_RECORDS = ("REFR", "ACHR", "ACRE")


@dataclass(frozen=True)
class VoiceSource:
    """Whose recordings: their folder below sound\\voice, the archives (a later one overrides), and the plugin file.

    No archives: they are files of their own, as in most mods. mod: the mod's folder in the workspace (other_mods); ""
    for what is in the game's own Data folder. masters: on so many other plugin files this one is built; its own records
    are numbered behind theirs.
    """

    folder: str
    archives: tuple[str, ...]
    plugin: str
    mod: str = ""
    masters: int = 1

    @property
    def first_form(self) -> int:
        """What is added to the form ids in the file names to get the ones in the plugin file."""
        return 0 if self.plugin == "FalloutNV.esm" else self.masters * FORMS_OF_A_PLUGIN


class VoiceFile(NamedTuple):
    """One recording."""

    file: str
    archive: str
    formid: int
    response: int
    seconds: float
    ogg: bytes


class Condition(NamedTuple):
    """A condition of a dialogue record: function(parameter) compared with value."""

    function: int
    parameter: int
    comparison: int
    value: float


@dataclass
class Response:
    """What is said, with the emotion the game marks it with and the writer's notes."""

    emotion: str
    emotion_value: int
    text: str = ""
    notes: str = ""


@dataclass
class Info:
    """A dialogue record: one answer, in one or more recordings."""

    topic: int | None
    order: int                      # its place in the plugin file
    quest: int | None = None
    prompt: str = ""                # what the player says, if it differs from the topic's text
    speaker: int | None = None
    conditions: list[Condition] = field(default_factory=list)
    responses: dict[int, Response] = field(default_factory=dict)
    choices: int = 0                # topics offered afterwards
    followups: int = 0              # records that play by themselves afterwards
    goodbye: bool = False           # the conversation ends


@dataclass
class Topic:
    """A topic: what the player can say, or an occasion on which something is said."""

    order: int
    editor_id: str = ""
    text: str = ""
    type: int | None = None

    @property
    def type_name(self) -> str:
        """The name of its type, "" if it has none of the known ones."""
        return TOPIC_TYPES[self.type] if self.type is not None and self.type < len(TOPIC_TYPES) else ""


@dataclass
class Quest:
    """A quest, as far as dialogue is concerned."""

    editor_id: str = ""
    name: str = ""


class Dialogue(NamedTuple):
    """The dialogue of a plugin file, by form id."""

    topics: dict[int, Topic]
    quests: dict[int, Quest]
    infos: dict[int, Info]


class Form(NamedTuple):
    """A record's type and editor id; base: what a placed reference is an instance of."""

    type: str
    editor_id: str
    base: int | None


def voice_files(data_folder: Path, source: VoiceSource) -> list[VoiceFile]:
    """All of somebody's recordings. A file that a later archive has too is taken from that one."""
    if not source.archives:
        return _loose_voice_files(data_folder, source)
    prefix = f"sound\\voice\\{source.folder}\\".lower()
    found: dict[str, VoiceFile] = {}
    for name in source.archives:
        path = data_folder / name
        if not path.exists():
            continue
        with bsa.Archive(path) as archive:
            for entry in archive.entries:
                lower = entry.path.lower()
                if not (lower.startswith(prefix) and lower.endswith(".ogg")):
                    continue
                match = VOICE_FILE_NAME.search(lower)
                if not match:       # a file the game can't use: its name lacks the number of the response
                    continue
                ogg = archive.read(entry)
                file = entry.path.split("\\")[-1]
                formid = source.first_form | int(match.group(1), 16)
                voice = VoiceFile(file, name, formid, int(match.group(2)), bsa.ogg_duration(ogg), ogg)
                found[file.lower()] = voice
    return list(found.values())


def _loose_voice_files(data_folder: Path, source: VoiceSource) -> list[VoiceFile]:
    """The recordings that aren't in an archive."""
    found = []
    for path in sorted((data_folder / "Sound" / "Voice" / source.folder).glob("*")):
        match = VOICE_FILE_NAME.search(path.name.lower())
        if match:
            data = path.read_bytes()
            seconds = bsa.wav_duration(data) or bsa.ogg_duration(data)
            formid = source.first_form | int(match.group(1), 16)
            found.append(VoiceFile(path.name, "", formid, int(match.group(2)), seconds, data))
    return found


def _parse_info(record: esm.Record, topic: int | None, order: int) -> Info:
    """Reads an INFO record."""
    info = Info(topic, order)
    response = None
    for kind, data in record.subrecords():
        if kind == "QSTI":
            info.quest = esm.uint32(data)
        elif kind == "RNAM":
            info.prompt = esm.text(data)
        elif kind == "ANAM":
            info.speaker = esm.uint32(data)
        elif kind == "DATA" and len(data) >= 3:
            info.goodbye = bool(data[2] & 1)
        elif kind == "TCLT":
            info.choices += 1
        elif kind == "TCFU":
            info.followups += 1
        elif kind == "CTDA" and len(data) >= 16:
            function = struct.unpack_from("<H", data, 8)[0]
            value = struct.unpack_from("<f", data, 4)[0]
            info.conditions.append(Condition(function, esm.uint32(data, 12), data[0] >> 5, value))
        elif kind == "TRDT":
            emotion, strength = struct.unpack_from("<Ii", data, 0)
            response = Response(EMOTIONS[emotion] if emotion < len(EMOTIONS) else str(emotion), strength)
            info.responses[data[12]] = response
        elif kind == "NAM1" and response is not None:
            response.text = esm.text(data)
        elif kind == "NAM2" and response is not None:
            response.notes = esm.text(data)
    return info


def _names(record: esm.Record) -> tuple[str, str]:
    """(editor id, name) of a record: its first EDID and FULL."""
    names: dict[str, str] = {}
    for kind, data in record.subrecords():
        if kind in ("EDID", "FULL") and kind not in names:
            names[kind] = esm.text(data)
    return names.get("EDID", ""), names.get("FULL", "")


def read_dialogue(plugin: esm.Buffer, wanted: Iterable[int]) -> Dialogue:
    """Every topic and quest of a plugin file, and the dialogue records with these form ids."""
    wanted = set(wanted)
    dialogue = Dialogue({}, {}, {})
    for label, start, end in esm.top_groups(plugin):
        if label == "QUST":
            for record, _ in esm.walk(plugin, start, end):
                if record.type == "QUST":
                    dialogue.quests[record.formid] = Quest(*_names(record))
        elif label == "DIAL":
            for order, (record, parents) in enumerate(esm.walk(plugin, start, end)):
                if record.type == "DIAL":
                    topic_type = next((data[0] for kind, data in record.subrecords() if kind == "DATA"), None)
                    dialogue.topics[record.formid] = Topic(order, *_names(record), topic_type)
                elif record.type == "INFO" and record.formid in wanted:
                    in_topic = bool(parents) and parents[-1].kind == TOPIC_CHILDREN
                    topic = esm.uint32(parents[-1].label) if in_topic else None
                    dialogue.infos[record.formid] = _parse_info(record, topic, order)
    return dialogue


def resolve_forms(plugin: esm.Buffer, formids: set[int]) -> dict[int, Form]:
    """What these form ids are; the bases of placed references are looked up as well."""
    forms = _find_forms(plugin, formids)
    bases = {form.base for form in forms.values() if form.base is not None} - set(forms)
    forms.update(_find_forms(plugin, bases))
    return forms


def _find_forms(plugin: esm.Buffer, formids: set[int]) -> dict[int, Form]:
    """One pass over the plugin file for resolve_forms."""
    found = {}
    for record, _ in esm.walk(plugin) if formids else ():
        if record.formid not in formids:
            continue
        editor_id, base = "", None
        for kind, data in record.subrecords():
            if kind == "EDID":
                editor_id = esm.text(data)
            elif kind == "NAME" and record.type in PLACED_RECORDS:
                base = esm.uint32(data)
        found[record.formid] = Form(record.type, editor_id, base)
    return found


def speakers_of(info: Info) -> set[int]:
    """Who says it: the record's own speaker, and everybody its conditions name."""
    speakers = {info.speaker} if info.speaker else set()
    for condition in info.conditions:
        required = (condition.comparison == EQUAL and condition.value == 1.0) or (
            condition.comparison == NOT_EQUAL and condition.value == 0.0
        )
        if condition.function in (GET_IS_ID, GET_IS_REFERENCE) and required:
            speakers.add(condition.parameter)
    return speakers


def name_of(formid: int, forms: dict[int, Form]) -> str:
    """The editor id of a form, or its number; for a placed reference also what it is an instance of."""
    form = forms.get(formid, Form("?", "", None))
    label = form.editor_id or f"{formid:08X}"
    if form.base is None:
        return label
    base = forms.get(form.base, Form("?", "", None))
    return f"{label} (ref of {base.editor_id or f'{form.base:08X}'})"


def split_directions(text: str) -> tuple[str, str]:
    """Takes the stage directions out: '{rasping}No... {Beat}fine.' -> ('No... fine.', 'rasping | Beat')."""
    directions = [direction.strip() for direction in STAGE_DIRECTION.findall(text)]
    spoken = re.sub(r"\s{2,}", " ", STAGE_DIRECTION.sub(" ", text)).strip()
    return spoken, " | ".join(directions)

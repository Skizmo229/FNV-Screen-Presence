# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Finds the recorded lines of Mr. House that nothing in the game ever plays, so that no video is spent on them.

It follows his conversations through the game's plugin file, and through patches that change it: from his greetings,
from every topic that a script or a package names, and from those that are always on offer, through the choices that
each answer offers. What that never reaches is cut content. Only links are judged, and who may say an answer, but no
other condition, so a line that is reached can still be hard to get.
"""
from __future__ import annotations

import struct
from collections import Counter, defaultdict
from collections.abc import Iterable, Sequence
from dataclasses import dataclass, field
from pathlib import Path
from typing import NamedTuple

from .. import config
from ..fnv import esm
from ..fnv.dialogue import EQUAL, GET_IS_ID, TOPIC_CHILDREN
from . import folders, script
from .generator import UNHEARD_TABLE
from .tables import write_table

HIS_QUEST = 0x00116B58                              # VDialogueMrHouse: what he says on his big screen
SAID_WITH_GOODIES = {0x00158264, 0x00158265, 0x00158266, 0x00158267}    # cut answers that the mod Goodies brings back
OUTDATED = "OUTDATED"                               # in the name of a speaker who is no longer in the game
DELETED = 0x20                                      # a record's flag
ALWAYS_ON_OFFER = 2                                 # a topic's flag
TOPIC_LINKS = ("TCLT", "NAME")                      # subrecords of an answer that offer or add a topic
# Records whose data may hold the number of a topic
NAMING_RECORDS = ("SCPT", "PACK", "QUST", "TACT", "NPC_", "CREA", "TERM", "IDLE")
SHORTEST_LINK, LONGEST_LINK = 4, 64                 # subrecords of such a size are searched for it, in bytes


class TopicLinks(NamedTuple):
    """What matters about a topic here."""

    editor_id: str
    quests: set[int]
    flags: int


@dataclass
class Answer:
    """What matters about a dialogue record here."""

    topic: int | None
    quest: int | None
    deleted: bool
    leads_to: list[int]                             # topics that it offers, and forms that its script names
    speakers: list[int]                             # who may say it, if its conditions name somebody


@dataclass
class Links:
    """Everything that leads to a topic, from all the plugin files that were read."""

    names: dict[int, str] = field(default_factory=dict)
    topics: dict[int, TopicLinks] = field(default_factory=dict)
    answers: dict[int, Answer] = field(default_factory=dict)
    named_by: defaultdict[int, set[str]] = field(default_factory=lambda: defaultdict(set))


def _read_topic(record: esm.Record, subrecords: Sequence[tuple[str, bytes]], links: Links) -> None:
    """A patch may add a topic to more quests, so these are collected."""
    old = links.topics.get(record.formid)
    data = next((data for kind, data in subrecords if kind == "DATA"), b"\0\0")
    quests = {esm.uint32(data) for kind, data in subrecords if kind == "QSTI"}
    links.topics[record.formid] = TopicLinks(
        editor_id=links.names[record.formid],
        quests=quests | (old.quests if old else set()),
        flags=data[1] if len(data) > 1 else 0,
    )


def _required_speakers(subrecords: Iterable[tuple[str, bytes]]) -> list[int]:
    """The speakers that an answer's conditions ask for: GetIsID(speaker) == 1, or != 0."""
    speakers = []
    for kind, data in subrecords:
        if kind == "CTDA" and struct.unpack_from("<H", data, 8)[0] == GET_IS_ID:
            comparison, value = data[0] >> 5, struct.unpack_from("<f", data, 4)[0]
            if (comparison == EQUAL) == (value == 1):
                speakers.append(esm.uint32(data, 12))
    return speakers


def _read_answer(
    record: esm.Record, subrecords: Sequence[tuple[str, bytes]], parents: Sequence[esm.Parent], links: Links
) -> None:
    """In a patch, an answer may stand outside its topic's group; then the game's own file knows the topic."""
    old = links.answers.get(record.formid)
    topic = next((esm.uint32(parent.label) for parent in reversed(parents) if parent.kind == TOPIC_CHILDREN), None)
    choices = [esm.uint32(data) for kind, data in subrecords if kind in TOPIC_LINKS]
    script_forms = [esm.uint32(data) for kind, data in subrecords if kind == "SCRO"]
    links.answers[record.formid] = Answer(
        topic=topic or (old.topic if old else None),
        quest=next((esm.uint32(data) for kind, data in subrecords if kind == "QSTI"), None),
        deleted=bool(record.flags & DELETED),
        leads_to=choices + script_forms,
        speakers=_required_speakers(subrecords),
    )


def _read_naming(record: esm.Record, subrecords: Iterable[tuple[str, bytes]], links: Links) -> None:
    """Every number in the record's short subrecords could be the form id of a topic that it uses."""
    label = f"{record.type} {links.names[record.formid]}"
    for _, data in subrecords:
        if SHORTEST_LINK <= len(data) <= LONGEST_LINK:
            for offset in range(0, len(data) - 3, 4):
                links.named_by[esm.uint32(data, offset)].add(label)


def read_links(plugins: Iterable[Path]) -> Links:
    """Reads the game's plugin file and its patches, a later one over an earlier one."""
    links = Links()
    for path in plugins:
        plugin = path.read_bytes()
        for record, parents in esm.walk(plugin):
            if record.type not in ("DIAL", "INFO", *NAMING_RECORDS):
                continue
            subrecords = list(record.subrecords())
            editor_id = next((esm.text(data) for kind, data in subrecords if kind == "EDID"), "")
            links.names[record.formid] = editor_id or links.names.get(record.formid, "")
            if record.type == "DIAL":
                _read_topic(record, subrecords, links)
            elif record.type == "INFO":
                _read_answer(record, subrecords, parents, links)
            else:
                _read_naming(record, subrecords, links)
    return links


def _first_topics(links: Links) -> set[int]:
    """The topics with which a conversation can begin, or that he can say without one."""
    greetings = {topic for topic, about in links.topics.items() if about.editor_id == "GREETING"}
    his = {topic for topic, about in links.topics.items() if HIS_QUEST in about.quests}
    return greetings | {
        topic for topic in his if topic in links.named_by or links.topics[topic].flags & ALWAYS_ON_OFFER
    }


def heard_answers(links: Links, his_answers: dict[int, Answer]) -> set[int]:
    """The answers that a conversation can reach."""
    by_topic: defaultdict[int | None, list[int]] = defaultdict(list)
    for formid, answer in his_answers.items():
        by_topic[answer.topic].append(formid)
    reached = _first_topics(links)
    waiting = list(reached)
    heard = set()
    while waiting:
        for formid in by_topic[waiting.pop()]:
            answer = his_answers[formid]
            if any(OUTDATED in links.names.get(speaker, "") for speaker in answer.speakers):
                continue
            heard.add(formid)
            for form in answer.leads_to:
                if form in links.topics and form not in reached:
                    reached.add(form)
                    waiting.append(form)
    return heard


def run(patches: Sequence[Path]) -> None:
    """The step "unheard": writes the table of the lines that are never heard."""
    links = read_links([config.game_data() / "FalloutNV.esm", *patches])
    his_answers = {
        formid: answer for formid, answer in links.answers.items() if answer.quest == HIS_QUEST and not answer.deleted
    }
    heard = heard_answers(links, his_answers) | SAID_WITH_GOODIES
    lines = script.read_script("house")
    unheard = []
    other_quests: Counter[str] = Counter()
    for line in lines:
        formid = int(line.record, 16)
        if formid not in his_answers:
            other_quests[line.quest] += 1
        elif formid not in heard:
            speakers = " ".join(links.names.get(form, hex(form)) for form in his_answers[formid].speakers)
            row = {
                "line_id": line.line_id,
                "voice_file": line.voice_file,
                "topic": line.topic,
                "seconds": line.duration_s,
                "who": speakers,
                "line": line.house_line,
            }
            unheard.append(row)
    path = folders.videos() / UNHEARD_TABLE
    write_table(path, unheard, ["line_id", "voice_file", "topic", "seconds", "who", "line"])
    print(f"{len(unheard)} of {len(lines)} lines are never heard: {path}")
    print(f"not judged, as they belong to other quests: {dict(other_quests)}")

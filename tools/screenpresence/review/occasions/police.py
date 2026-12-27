# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""When the police robots say their lines."""
from __future__ import annotations

from collections.abc import Mapping, Sequence

from ...faces.acting.lines import Line
from ...faces.acting.script import Script
from ...faces.characters.police import POLICE
from ...fnv.dialogue import Quest, Topic
from ..face_review import FaceReview, MouthPart, Occasion, Part, face_page, what_you_say
from ..page_data import Accent, Tab
from .shouts import SHOUTS

# How the names of their topics begin. Without a cue it is what the player says.
OCCASIONS = {
    "VFSSecuritronHalt": Occasion("gate", "You walk up to the gate"),
    "VFSSecuritronKill": Occasion("gate", "You try to run through the gate"),
    "VDialogueTheStreetSS1": Occasion("strip", "To the women in the fountain"),
    "VFreeformFreesideVFSS": Occasion("gate", ""),
    "VFreeformTheStreet01": Occasion("law", ""),
    "VMS18SecuritronAlert": Occasion("law", "You report a murder"),
    "VMS18SecuritronArrest": Occasion("law", "He arrests Heck Gunderson"),
    "VMS18SecuritronHeck": Occasion("law", "Heck Gunderson is dead"),
    "VHD": Occasion("dam", ""),
    "GOODBYE": Occasion("strip", "He says goodbye"),
    "HELLO": Occasion("passing", "You walk past him"),
    "GREETING": Occasion("strip", "You talk to him"),
}
AT_THE_GATE = ("119777_1", "159681_1", "15965b_1", "15965c_1")
NEWS_RECORDS = (*range(0x15d7df, 0x15d7e3), *range(0x15d823, 0x15d82a), 0x15d846, 0x15d847)    # "Be advised ..."
NEWS = [f"{record:x}_{response}" for record in NEWS_RECORDS for response in (1, 2)]
AT_THE_DAM = (*[f"{record:x}_1" for record in range(0x175747, 0x175750)], "1554d1_1", "1554d2_1", "15609e_1")
TABS = {
    **dict.fromkeys(NEWS, "news"),
    **dict.fromkeys(AT_THE_GATE, "gate"),
    **dict.fromkeys(AT_THE_DAM, "dam"),
    "154442_1": "law",
    "11f936_1": "fight",
}

GRUNTS = [f"{record:x}_1" for record in range(0x15ef19, 0x15ef23)]
BREAKDOWNS = [f"{record:x}_1" for record in range(0x15ef14, 0x15ef17)]
BUZZING = ("11976e_1", "11976f_1")
TRICKED = ("11976e_1", "11976e_2", "11976f_1", "11976f_2")


def _occasion_of(_quest: Quest, topic: Topic) -> Occasion:
    """A shout, or what the beginning of the topic's name tells."""
    name = topic.editor_id
    if name in SHOUTS:
        return Occasion("fight", SHOUTS[name])
    for beginning, occasion in OCCASIONS.items():
        if name.startswith(beginning):
            return Occasion(occasion.tab, occasion.cue or what_you_say(topic))
    raise KeyError(name)


def _tabs(_lines: Sequence[Line], _script: Script) -> Mapping[str, str]:
    """Lines whose topic would put them somewhere else."""
    return TABS


POLICE_REVIEW = FaceReview(
    character=POLICE,
    page=face_page(
        POLICE,
        "Police",
        Accent("#1f4e96", "#ffffff", "#8fb8f2", "#0c1726"),
        (
            Tab("strip", "On the Strip"),
            Tab("news", "Be advised"),
            Tab("gate", "Freeside gate"),
            Tab("law", "Vault 21 and arrests"),
            Tab("fight", "Fights and alarms"),
            Tab("dam", "Hoover Dam"),
            Tab("passing", "Same words, in passing"),
        ),
    ),
    filmed=Part(780, 123, 72),
    mood_part=Part(524, 236, 326),
    mouth=MouthPart(0.28, 0.5, 0.42),
    occasion_of=_occasion_of,
    tabs=_tabs,
    cues={
        **dict.fromkeys(TRICKED, "You trick him with your knowledge of robots"),
        "119770_1": "You try to trick him, without success",
        "119777_1": "You come to the gate",
        "11f936_1": "You are where you shouldn't be",
        "161204_1": "He doesn't like you",
    },
    noises={
        **dict.fromkeys(GRUNTS, "(grunt)"),
        **dict.fromkeys(BREAKDOWNS, "(breaks down)"),
        **dict.fromkeys(BUZZING, "(buzzing and clicking)"),
    },
    first=("15d82e_1", "119777_1", "154442_1", "15d7e1_1"),
    repeats="passing",
)

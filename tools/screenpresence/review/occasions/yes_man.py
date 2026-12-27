# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""When Yes Man says his lines. His topics don't tell much, but the headings in his moods.txt do."""
from __future__ import annotations

from collections.abc import Mapping, Sequence

from ...faces.acting.lines import Line
from ...faces.acting.script import Script
from ...faces.characters.yes_man import YES_MAN
from ...fnv.dialogue import Quest, Topic
from ..face_review import FaceReview, MouthPart, Occasion, Part, face_page, what_you_say
from ..page_data import Accent, Tab
from .shouts import SHOUTS

HEADING = "# ---"
TAB_OF_HEADING = {
    "greetings and small talk": "hello",
    "after you destroyed him the last time": "hello",
    "who he is": "who",
    "Benny and the Chip": "benny",
    "the courier": "who",
    "the plan": "plan",
    "the tribes": "tribes",
    "on the way to the Lucky 38, and in the mainframe": "mainframe",
    "what the new Securitrons can do": "mainframe",
    "the lights": "mainframe",
    "President Kimball": "battle",
    "the battle": "battle",
    "shouts": "shouts",
}
BEFORE_THE_FIRST_HEADING = "hello"      # greetings and small talk
AGAIN = "again"
SHORTEST_REPEAT = 20        # letters: a shorter line with the words of another one stays in its own tab

AFTER_HIS_DEATH = ("16119b_1", "16119c_1", "16119d_1", "16119e_1", "16119f_1", "1611a0_1")
ON_THE_WAY = ("16076f_1", "160770_1", "160771_1", "160772_1", "160773_1")
TO_GENERAL_OLIVER = ("15a0cc_1", "15a0d2_1", "15a0d3_1")


def read_tabs(moods_text: str) -> dict[str, str]:
    """{line: its tab} from the headings of moods.txt, in the order of that file."""
    tabs = {}
    tab = BEFORE_THE_FIRST_HEADING
    for row in moods_text.splitlines():
        if row.startswith(HEADING):
            tab = TAB_OF_HEADING[row.removeprefix(HEADING).strip()]
        elif row.strip() and not row.startswith("#"):
            tabs[row.split(":")[0]] = tab
    return tabs


def _tabs(lines: Sequence[Line], script: Script) -> Mapping[str, str]:
    """The headings' tabs; a line with the words and moods of an earlier one goes to the tab for those."""
    tabs = read_tabs((YES_MAN.data_folder / "moods.txt").read_text(encoding="utf-8"))
    places = {line_id: place for place, line_id in enumerate(tabs)}
    seen = set()
    for line in sorted(lines, key=lambda line: places[line.id]):
        letters = "".join(letter for letter in line.text.lower() if letter.isalnum())
        performance = letters, script.directions_for(line.id)
        if len(letters) > SHORTEST_REPEAT and performance in seen:
            tabs[line.id] = AGAIN
        seen.add(performance)
    return tabs


def _occasion_of(_quest: Quest, topic: Topic) -> Occasion:
    """What he answers. The tab is only a guess for a line that isn't in moods.txt yet."""
    name = topic.editor_id
    if name in SHOUTS:
        return Occasion("shouts", SHOUTS[name])
    if name in ("GREETING", "HELLO"):
        return Occasion("hello", "He greets you")
    if name == "GOODBYE":
        return Occasion("hello", "He says goodbye")
    return Occasion("plan", what_you_say(topic))


YES_MAN_REVIEW = FaceReview(
    character=YES_MAN,
    page=face_page(
        YES_MAN,
        "Yes Man",
        Accent("#1f6b45", "#ffffff", "#7fd3a4", "#0b1d14"),
        (
            Tab("hello", "Hello and goodbye"),
            Tab("who", "Who he is"),
            Tab("benny", "Benny and the Chip"),
            Tab("plan", "The plan"),
            Tab("tribes", "The tribes"),
            Tab("mainframe", "In the Lucky 38"),
            Tab("battle", "Kimball and the dam"),
            Tab("shouts", "Fights and shouts"),
            Tab(AGAIN, "Same words again"),
        ),
    ),
    filmed=Part(740, 148, 122),
    mood_part=Part(652, 186, 156),
    mouth=MouthPart(0.18, 0.4, 0.6),
    occasion_of=_occasion_of,
    tabs=_tabs,
    cues={
        **dict.fromkeys(AFTER_HIS_DEATH, "You destroyed him the last time"),
        **dict.fromkeys(ON_THE_WAY, "He rolls to the Lucky 38"),
        **dict.fromkeys(TO_GENERAL_OLIVER, "To General Oliver"),
        "1164f1_1": "You meet him",
        "1554d6_1": "In the dam's control room",
    },
    first=("1164f1_1", "1164ee_2", "1164ec_1"),
    repeats=AGAIN,
)

# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""When Victor says his lines: his tabs are the places where the player meets him."""
from __future__ import annotations

from ...faces.characters.victor import VICTOR
from ...fnv.dialogue import Quest, Topic
from ..face_review import FaceReview, MouthPart, Occasion, Part, face_page, what_you_say
from ..page_data import Accent, Tab
from .shouts import SHOUTS

TAB_OF_QUEST = {
    "VCG00": "grave",
    "VFreeformGoodsprings": "goodsprings",
    "VES01aVictorInNovac": "novac",
    "VES01bVictorInBoulder": "boulder",
    "VES01VictorGSMyBodyguard": "bodyguard",
    "VDialogueLucky38Entrance": "lucky38",
    "vFreeformTheStreet02": "messenger",
    "VFreeformTheStreet02": "messenger",
}


def _occasion_of(quest: Quest, topic: Topic) -> Occasion:
    """His quests are places, but for the shouts and for what he says about the lights of the El Dorado."""
    if topic.editor_id in SHOUTS:
        return Occasion("shouts", SHOUTS[topic.editor_id])
    if "ElDorado" in topic.editor_id:
        return Occasion("lights", "")
    tab = TAB_OF_QUEST[quest.editor_id]
    if topic.editor_id in ("GREETING", "HELLO"):
        return Occasion(tab, "He greets you")
    return Occasion(tab, what_you_say(topic))


VICTOR_REVIEW = FaceReview(
    character=VICTOR,
    page=face_page(
        VICTOR,
        "Victor",
        Accent("#0a6468", "#ffffff", "#58c9c6", "#0c1c1c"),
        (
            Tab("grave", "Out of the grave"),
            Tab("goodsprings", "Goodsprings"),
            Tab("novac", "Novac"),
            Tab("boulder", "Boulder City"),
            Tab("bodyguard", "After he saves you"),
            Tab("lucky38", "Lucky 38"),
            Tab("lights", "El Dorado lights"),
            Tab("shouts", "Fights and shouts"),
            Tab("messenger", "The messenger on the Strip"),
        ),
    ),
    filmed=Part(720, 150, 40),
    mood_part=Part(392, 372, 256),
    mouth=MouthPart(0.36, 0.46, 0.42),
    occasion_of=_occasion_of,
)

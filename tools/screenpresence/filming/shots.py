# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The trailer's shots in their order: where, who says what, how the camera moves, what happens, and how it is cut.

film.py films them, trailer.py puts them together. The seconds of a shot are counted from when its camera sets out. The
name of a shot is also the name of its recordings. Voices are named by their files in the game's archives.
"""
from __future__ import annotations

from dataclasses import dataclass, field

from . import cues
from .camera_ways import thrown_back, walk_to_house, walk_to_victor
from .cameras import ScreenView, View, aim, at_screen
from .cues import Cue
from .places import (
    BENNYS_WORKSHOP, CAMP, DOC_MITCHELLS_HOUSE, HOUSE_SCREEN, HOUSE_VOICE, JANE_VOICE, JANES_CORNER, MUGGY_VOICE,
    PENTHOUSE_ELEVATOR, SECURITRON_VOICE, SINK, STRIP, VICTORS_SHACK, YES_MAN_VOICE, RobotPlace,
)
from .scene import HOUSES_HOUR, ON_CONCRETE, VICTORS_HOUR, Camera, Scene, gliding, going, house_view

FIRST_WORD_S = 1.1              # when somebody starts to speak, if nothing else is said
AFTER_LAST_WORD_S = 1.6         # how long the camera goes on after the last word

VICTOR_AT_HOME = SECURITRON_VOICE + "vfreeformg_vfreeformgoodsp_0010b199_1.ogg"
QUIET_PLACES = (BENNYS_WORKSHOP, SINK)
HOUSE_GREETING = HOUSE_VOICE + "vdialoguemrhouse_greeting_00116b50_"         # its two sentences: with "1.ogg", "2.ogg"


@dataclass(frozen=True)
class Line:
    """Something that is said: when, and the voice file in the game."""

    at_s: float
    voice: str


@dataclass(frozen=True)
class Quieter:
    """From a moment on the sound is turned down."""

    after_s: float              # counted from the first sound of the last line
    volume: float


@dataclass(frozen=True)
class Cut:
    """What the trailer takes of a shot, and what is changed in it."""

    before_s: float = 0.55                              # so much before the first word
    after_s: float = 0.45                               # so much after the last word
    grade: str | None = None                            # an ffmpeg filter for places that are very dark
    lighter_after_s: float | None = None                # lighter from then on, counted as in Quieter
    quieter: Quieter | None = None
    volume_before_speech: float | None = None           # of everything until just before the first word


@dataclass(frozen=True)
class ExpectedLog:
    """What the plugin has to write into its log during a shot, or the shot has failed."""

    line_end: str
    at_least: int


@dataclass(frozen=True)
class Shot(Scene):
    """One shot."""

    lines: tuple[Line, ...]
    cues: tuple[Cue, ...] = ()
    after_s: float = AFTER_LAST_WORD_S
    speaks_by_himself: bool = False                     # a cue makes the game say the lines: they are not played
    reload_afterwards: bool = False                     # somebody has died, or the weather is another one
    is_quiet_place: bool = False                        # nothing is heard there but the lines, and a hum
    expected_log: ExpectedLog | None = None
    cut: Cut = field(default_factory=Cut)


# ---------------------------------------------------------------- one after the other

def _doc() -> Shot:
    """The beginning of the game: the player leaves Doc Mitchell's house and walks up to Victor."""
    speaks_s, line_s = 9.6, 5.92
    return Shot(
        "doc", "out of Doc Mitchell's house, to Victor", DOC_MITCHELLS_HOUSE,
        going(walk_to_victor(DOC_MITCHELLS_HOUSE.screen, speaks_s + line_s + 1.2)),
        hour=9.0,
        lines=(Line(speaks_s, SECURITRON_VOICE + "vfreeformg_greeting_0010777c_1.ogg"),),
        cues=(Cue(0.0, "the door opens", cues.door_opens()), Cue(1.05, "the door closes", cues.door_closes())),
        after_s=1.0,
        reload_afterwards=True,
        # The whole walk. Its door, wind and steps are far below the voices, so they are raised.
        cut=Cut(before_s=speaks_s + 0.25, after_s=0.6, volume_before_speech=10 ** (10 / 20)),
    )


def _vic() -> Shot:
    """Victor at the door of his shack, with a line that he only has in Goodsprings."""
    return Shot(
        "vic", "Victor at his shack", VICTORS_SHACK,
        gliding(VICTORS_SHACK, ScreenView(245, -30, -6, 52, 8), ScreenView(108, -14, -9, 50, 2)),
        hour=VICTORS_HOUR,
        lines=(Line(FIRST_WORD_S, VICTOR_AT_HOME),),
        reload_afterwards=True,
        cut=Cut(before_s=0.7, grade="eq=gamma=1.15:contrast=1.03"),         # his porch is in the shade
    )


def _robot(
    name: str, title: str, place: RobotPlace, camera: Camera, voice: str, hour: float | None = None, cut: Cut = Cut()
) -> Shot:
    """A robot that says one line, and nothing else happens."""
    line = Line(FIRST_WORD_S, voice)
    return Shot(name, title, place, camera, hour, (line,), is_quiet_place=place in QUIET_PLACES, cut=cut)


def _hat() -> Shot:
    """Over General Oliver's shoulder: his hat in front, the soldiers' screens behind it."""
    general, soldier = CAMP.general_position, CAMP.front_soldier.position

    def over_shoulder(east: float, north: float, look_up: float, field_of_view: float) -> View:
        eye = (general.x + east, general.y + north, general.z + 138)
        return aim(eye, (soldier.x + 60, soldier.y, soldier.z + look_up), field_of_view)

    return Shot(
        "hat", "the army likes the General's hat", CAMP,
        Camera(over_shoulder(118, 50, 126, 47), over_shoulder(125, 44, 130, 37)),
        hour=7.5,                                       # the morning sun is on the hat
        lines=(
            Line(FIRST_WORD_S, SECURITRON_VOICE + "vfreeformh_vhdindependente_0015a0cf_1.ogg"),
            Line(FIRST_WORD_S + 3.4, SECURITRON_VOICE + "vfreeformh_vhdindependente_0015a0d0_1.ogg"),
        ),
    )


def _red() -> Shot:
    """The red alert: the screens turn red. At the end an explosion kills the soldiers, and their screens go out."""
    last_line_s, last_line_length_s = 5.9, 2.41
    explosion_s = last_line_s + last_line_length_s + 0.25
    dying_s = 2.8                                       # how much of what follows is in the trailer
    watching_s = 3.4                                    # and how much is filmed
    soldier = CAMP.front_soldier
    start = at_screen(soldier, ScreenView(165, -12, -12, 55, 4))
    end = at_screen(soldier, ScreenView(104, -3, -12, 50, 0))
    thrown_to = at_screen(soldier, ScreenView(150, -10, -9, 58, 8))
    return Shot(
        "red", "red alert, and an explosion", CAMP,
        Camera(start, end, thrown_back(start, end, thrown_to, explosion_s, explosion_s + watching_s)),
        hour=17.5,                                      # the evening sun is behind the red screens
        lines=(
            Line(2.6, SECURITRON_VOICE + "vdialogues_normaltocombat_0015ef00_1.ogg"),
            Line(last_line_s, SECURITRON_VOICE + "vdialoguesecuritron_attack_0015eee1_1.ogg"),
        ),
        cues=(
            Cue(1.0, "the screens turn red", cues.red_alert()),
            Cue(explosion_s, "the explosion", cues.explosion()),
            Cue(explosion_s + 0.5, "the soldiers die", cues.soldiers_die()),    # when the fire no longer hides them
        ),
        after_s=0.25 + watching_s,
        reload_afterwards=True,
        expected_log=ExpectedLog("in a fight: red", 3),
        cut=Cut(
            before_s=2.5,                               # the alert needs room to come on
            after_s=explosion_s - last_line_s - last_line_length_s + dying_s,
            # The game's camera has got used to the fire, and the smoke is dark: lighter, so that the faces can be seen.
            lighter_after_s=explosion_s - last_line_s + 0.15,
            quieter=Quieter(explosion_s - last_line_s - 0.05, 0.95),
        ),
    )


def _meet() -> Shot:
    """One long shot of the first meeting with Mr. House: from the elevator down to his screen, then he greets.

    The game lets him speak itself. Then the plugin knows a line half a second before it is heard, as always when he
    speaks, and moves him into it without a jump; a voice that a script plays comes without notice.
    """
    speaks_s, second_sentence_s, second_length_s, after_s = 6.7, 9.1, 5.94, 2.7
    seconds = speaks_s + second_sentence_s + second_length_s + after_s
    way = walk_to_house(HOUSE_SCREEN, house_view(ScreenView(250, 0, -3, 50, 0)), seconds)
    return Shot(
        "meet", "from the elevator to Mr. House", PENTHOUSE_ELEVATOR, going(way, ON_CONCRETE),
        hour=HOUSES_HOUR,
        lines=(Line(speaks_s, HOUSE_GREETING + "1.ogg"), Line(speaks_s + second_sentence_s, HOUSE_GREETING + "2.ogg")),
        cues=(Cue(speaks_s - 0.4, "Mr. House greets", cues.house_greets()),),
        after_s=after_s,
        speaks_by_himself=True,
        reload_afterwards=True,
        cut=Cut(before_s=speaks_s + 0.1, after_s=1.9, volume_before_speech=10 ** (-2 / 20)),
    )


WORKSHOP_CUT = Cut(grade="eq=gamma=1.10")               # Benny's workshop is very dark, and so is the Sink
SINK_CUT = Cut(grade="eq=gamma=1.30:contrast=1.06")

SHOTS = (
    _doc(),
    _vic(),
    _robot(
        "cop", "a policeman on the Strip, the Lucky 38 behind him", STRIP,
        gliding(STRIP, ScreenView(160, -14, -16, 60, -14), ScreenView(106, -4, -14, 56, -5)),
        SECURITRON_VOICE + "vdialogues_greeting_0015d7e1_1.ogg", hour=20.5,
    ),
    _robot(
        "yes1", "Yes Man in Benny's workshop", BENNYS_WORKSHOP,
        gliding(BENNYS_WORKSHOP, ScreenView(145, 16, -8, 50, 3), ScreenView(96, 0, -9, 50, 0)),
        YES_MAN_VOICE + "vmqtops_greeting_001588df_2.ogg", cut=WORKSHOP_CUT,
    ),
    _robot(
        "yes2", "Yes Man, from the other side", BENNYS_WORKSHOP,
        gliding(BENNYS_WORKSHOP, ScreenView(122, -24, -5, 50, 2), ScreenView(84, -8, -8, 50, 0)),
        YES_MAN_VOICE + "vmqtops_vmqtopsvmqtopsyesm_00160715_2.ogg", cut=WORKSHOP_CUT,
    ),
    _robot(
        "jane", "Jane in the penthouse", JANES_CORNER,
        gliding(JANES_CORNER, ScreenView(145, -18, -7, 50, 3), ScreenView(96, -4, -9, 50, 0)),
        JANE_VOICE + "vdialoguel_greeting_001560fc_1.ogg", hour=HOUSES_HOUR,
    ),
    _hat(),
    _red(),
    _robot(
        "mug1", "Muggy in the Sink", SINK,
        gliding(SINK, ScreenView(155, 20, 2, 50, 5), ScreenView(100, 4, 0, 50, 1)),
        MUGGY_VOICE + "nvdlc03dia_nvdlc03sinkmugg_00015f34_1.ogg", cut=SINK_CUT,
    ),
    _robot(
        "mug2", "Muggy, from the other side", SINK,
        gliding(SINK, ScreenView(124, -24, 8, 50, 3), ScreenView(84, -6, 3, 50, 0)),
        MUGGY_VOICE + "nvdlc03dia_nvdlc03dialogue_000128fd_1.ogg", cut=SINK_CUT,
    ),
    _meet(),
)
SHOT_BY_NAME = {shot.name: shot for shot in SHOTS}

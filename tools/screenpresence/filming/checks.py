# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Looks at things in the running game that no test can show: they are filmed, for somebody to watch.

They are not for the trailer. Before looking at the glitches that come by themselves:
python tools/sp.py film glitches on
"""
from __future__ import annotations

import shutil
import time
from collections.abc import Callable, Sequence
from dataclasses import dataclass

from . import cues, folders, session
from .camera_ways import round_screen
from .cameras import Point, ScreenView, View, aim, at_screen
from .cues import HOUSE, Cue
from .film import LogReader, carry_out, script_of_line, wait_for
from .game_link import GameLink
from .places import (
    CAMP, HOUSE_VOICE, NEW_VEGAS, OLD_WORLD_BLUES, PENTHOUSE_SCREEN, SECURITRON_VOICE, VICTOR, VICTOR_AT_HIS_SHACK,
    VICTORS_SHACK, YES_MAN_VOICE, Place,
)
from .progress import report
from .recorder import Recorder
from .scene import HOUSES_HOUR, VICTORS_HOUR, Scene, going, house_view, standing
from .script_lines import GameForm, Variable, declare, keep_form, move_camera, play_voice, set_form, stand_at
from .shots import FIRST_WORD_S, HOUSE_GREETING, SHOT_BY_NAME, VICTOR_AT_HOME
from .stage import Stage, camera_lines, set_up_lines

SETTLES_S = 3                       # after somebody has come or been moved
BEFORE_IT_BEGINS_S = 0.6            # the recording has begun


@dataclass(frozen=True)
class Check(Scene):
    """Something to look at."""

    seconds: float                  # how long it is filmed
    before: tuple[str, ...] = ()    # a script that prepares it
    guest: tuple[str, ...] = ()     # then a script that puts a robot in place that usually isn't there
    cues: tuple[Cue, ...] = ()
    after: tuple[str, ...] = ()     # a script that makes everything as it was


# ---------------------------------------------------------------- robots that wait, and Mr. House interrupted

VICTOR_CLOSE = standing(at_screen(VICTOR_AT_HIS_SHACK, ScreenView(115, -10, -8, 50, 1)))
HOUSE_CLOSE = standing(house_view(ScreenView(330, 0, -9, 50)))

WAITING = (
    Check(
        "waiting", "Victor only waits: the glitches that come now and then",
        VICTORS_SHACK, VICTOR_CLOSE, VICTORS_HOUR, 62,
    ),
    Check(
        "soldiers", "four soldiers only wait: each has glitches at his own times", CAMP,
        SHOT_BY_NAME["hat"].camera, 7.5, 45,        # nothing makes it set out: it stays where it starts
    ),
)
INTERRUPTING = Check(
    "interrupting", "Mr. House is interrupted: in the middle of a word, and while he waits for an answer",
    PENTHOUSE_SCREEN, HOUSE_CLOSE, HOUSES_HOUR, 44,
    cues=(
        Cue(1.0, "he greets", cues.house_greets()),
        Cue(5.0, "again, in the middle of a word", cues.house_greets()),
        Cue(27.0, "again, while he waits", cues.house_greets()),
        Cue(33, "cut off again", cues.house_greets()),
    ),
)

# ---------------------------------------------------------------- Yes Man on Mr. House's screen

YES_MAN_ON_SCREEN = GameForm("0016A21E")            # YesManMainframeREF
# The story as it is when Yes Man has taken over the Lucky 38: console commands.
YES_MAN_RULES = (
    "startquest VMQYesMan01", "startquest VMQYesMan02", "startquest VMQYesMan03",
    "set VMQYesMan01.YesManL38 to 1", "set VMQYesMan01.bUploaded to 1",
    "set VStoryEventMrHouseNeutralized to 1", "set VStoryEventSecuritronsUpgraded to 1",
    "set VStoryEventSecuritronsFort to 1", "set VStoryEventLucky38Relit to 0",
    "set VStoryEventKimballAssassination to 0",
    "setobjectivecompleted VMQYesMan01 70 1", "setstage VMQYesMan01 100", "setstage VMQYesMan02 100",
)


def _yes_man_on_screen() -> Check:
    """Yes Man in Mr. House's place."""
    both = declare("rH", "rY") + [set_form("rH", HOUSE), set_form("rY", YES_MAN_ON_SCREEN)]
    voice = play_voice("rY", YES_MAN_VOICE + "vmqtops_vmqtopsvmqtopsyesm_00160715_2.ogg")
    return Check(
        "yes_man_screen", "Yes Man on Mr. House's screen", PENTHOUSE_SCREEN, HOUSE_CLOSE, HOUSES_HOUR, 26,
        before=(*(f'Console "{command}"' for command in YES_MAN_RULES), *both, "rH.Disable", "rY.Enable"),
        cues=(Cue(1.5, "he speaks", [*both, voice]),),
        after=(*both, "rY.Disable", "rH.Enable"),
    )


# ---------------------------------------------------------------- robots that are put in Victor's place

THE_GUEST = [*declare("rNew"), f'set rNew to AuxVarGetRef "{Variable.GUEST}" 0 PlayerRef']


def _guest(name: str, title: str, robot: GameForm, seconds: float, voice: str | None = None) -> Check:
    """A robot from somewhere else, at Victor's shack while Victor is away. Speaks after a moment, if it has a voice."""
    before = [
        *declare("rWho", "rNew", "rBase"), set_form("rWho", VICTOR), set_form("rBase", robot),
        "set rNew to rWho.PlaceAtMe rBase 1 0 0", keep_form(Variable.GUEST, "rNew"),
        set_form("rWho", VICTOR), "rWho.Disable",
    ]
    place = stand_at("rNew", VICTOR_AT_HIS_SHACK.position, VICTOR_AT_HIS_SHACK.heading)
    camera = standing(at_screen(VICTOR_AT_HIS_SHACK, ScreenView(118, -12, -8, 50, 1)))
    speaks = (Cue(1.5, "he speaks", [*THE_GUEST, play_voice("rNew", voice)]),) if voice else ()
    after = (*THE_GUEST, "rNew.Disable", *declare("rWho"), set_form("rWho", VICTOR), "rWho.Enable")
    return Check(
        name, title, VICTORS_SHACK, camera, VICTORS_HOUR, seconds, tuple(before), (*THE_GUEST, *place), speaks, after,
    )


GUESTS = (
    _guest(
        "house_robot", "the robot through which Mr. House speaks at Hoover Dam",
        GameForm("159B21", NEW_VEGAS), 24, SECURITRON_VOICE + "vfreeformh_vfreeformhoover_00159b36_1.ogg",
    ),
    _guest("berserk", "a berserk robot of Old World Blues", GameForm("00A114", OLD_WORLD_BLUES), 20),
)

# ---------------------------------------------------------------- the screens in the control room of Hoover Dam

PANELS_POSITION = Point(8887.2, 7161.5, 11678.5)            # of the middle one of three


@dataclass(frozen=True, kw_only=True)
class ControlRoom(Place):
    """In front of the three screens on which Mr. House appears before the battle."""

    panel: GameForm

    def travel(self, hour: float | None) -> list[str]:
        """To the screens."""
        return declare("rP") + [set_form("rP", self.panel), "Player.MoveTo rP 0 -150 10"]

    def people(self) -> list[str]:
        """There is nobody."""
        return []

    def speaker(self) -> GameForm:
        """The screen in the middle."""
        return self.panel


CONTROL_ROOM = ControlRoom(arrival=PANELS_POSITION, panel=GameForm("00153FCE"))         # VHDMainControlPanel1REF
PANELS = {"rP1": "153FCE", "rP2": "1332A6", "rP3": "153FCD"}
OTHER_SCREENS = ("15F98F", "15F98E", "15F985", "15F984", "15F982")                      # on the walls


def _control_room(name: str, title: str, in_front: float, seconds: float, voice: str | None = None) -> Check:
    """The screens with Mr. House on all of them. in_front: where the camera is, so far north of them."""
    screens = [
        *declare(*PANELS, "rWall"), *(set_form(panel, GameForm(form, NEW_VEGAS)) for panel, form in PANELS.items()),
    ]
    before = screens + [f"{panel}.PlayGroup Forward 1" for panel in PANELS]     # the game's animation that shows him
    for form in OTHER_SCREENS:
        before += [set_form("rWall", GameForm(form, NEW_VEGAS)), "rWall.PlayGroup Forward 1"]
    x, y, z = PANELS_POSITION
    camera = standing(aim((x, y + in_front, z + 120), (x, y, z + 70), 60))
    speaks = (Cue(2.0, "his voice", [*screens, play_voice("rP1", voice)]),) if voice else ()
    return Check(name, title, CONTROL_ROOM, camera, None, seconds, tuple(before), cues=speaks)


CONTROL_ROOM_CHECKS = (
    _control_room(
        "dam_screens", "Mr. House on the screens at Hoover Dam", -260, 22,
        HOUSE_VOICE + "vhdhousebattle_greeting_001554d8_1.ogg",
    ),
    _control_room("dam_screens_behind", "the same screens from behind", 260, 4),
)

# ---------------------------------------------------------------- the curved glass, seen from both sides

ROUND_S = 12.4
SETS_OUT_S = 0.1


def _round_screen(
    name: str, title: str, place: Place, hour: float, voice: str, side_deg: float, view_from: Callable[[float], View]
) -> Check:
    """The camera goes from one side of a screen to the other, while somebody speaks on it."""
    way = round_screen(view_from, (-side_deg, side_deg), ROUND_S)
    return Check(
        name, title, place, going(way), hour, SETS_OUT_S + ROUND_S + 0.3,
        cues=(
            Cue(SETS_OUT_S, "the camera sets out", move_camera(ROUND_S)),
            Cue(SETS_OUT_S + FIRST_WORD_S, "he speaks", script_of_line(place, voice)),
        ),
    )


GLASS = (
    _round_screen(
        "glass_robot", "round Victor's screen", VICTORS_SHACK, VICTORS_HOUR, VICTOR_AT_HOME, 62,
        lambda side_deg: at_screen(VICTOR_AT_HIS_SHACK, ScreenView(150, side_deg, -6, 50, 1)),
    ),
    _round_screen(
        "glass_house", "round Mr. House's screen", PENTHOUSE_SCREEN, HOUSES_HOUR, HOUSE_GREETING + "1.ogg", 58,
        lambda side_deg: house_view(ScreenView(330, side_deg, -14, 58, 0)),
    ),
)

CHECKS = (*WAITING, INTERRUPTING, _yes_man_on_screen(), *GUESTS, *CONTROL_ROOM_CHECKS, *GLASS)
CHECK_BY_NAME = {check.name: check for check in CHECKS}


# ---------------------------------------------------------------- filming them

def film(recorder: Recorder, link: GameLink, names: Sequence[str]) -> None:
    """Films these checks. Each gives a video and what the plugin has written into its log meanwhile."""
    folders.checks().mkdir(parents=True, exist_ok=True)
    stage = Stage(link)
    for name in names:
        _film_one(recorder, stage, CHECK_BY_NAME[name])


def _get_ready(stage: Stage, check: Check) -> None:
    """Goes there, prepares everything, and puts everybody and the camera in place once more."""
    stage.go_to(check)
    if check.before:
        stage.link.run(check.before, "what comes before")
        time.sleep(SETTLES_S)
    if check.guest:
        stage.link.run(check.guest, "the guest in place")
        time.sleep(SETTLES_S)
    # Not Victor, if somebody else stands in his place.
    stage.link.run(camera_lines(check.camera) if check.guest else set_up_lines(check), "everybody in place")
    time.sleep(1)


def _film_one(recorder: Recorder, stage: Stage, check: Check) -> None:
    """Films a check."""
    _get_ready(stage, check)
    session.bring_game_to_front()
    log = LogReader()
    recorder.start()
    time.sleep(BEFORE_IT_BEGINS_S)
    zero = time.perf_counter()
    carry_out(check.cues, stage.link, zero, lambda cue: report(check.name, cue.what))
    wait_for(zero + check.seconds)
    video = folders.checks() / f"{check.name}.mkv"
    shutil.move(recorder.stop(), video)
    lines = log.text()
    video.with_suffix(".log").write_text(lines, encoding="utf-8")
    report(check.name, "->", video, "log lines:", lines.count("\n"))
    if check.after:
        stage.link.run(check.after, "what comes after")

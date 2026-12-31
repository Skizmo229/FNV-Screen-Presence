# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The list of the plugin's tests: which program runs with which arguments.

The programs are made from tests/plugin (docs/BUILDING.md); each says at the top of its source what its arguments mean.
An argument can name what run_tests.py fills in:

    {tests}     the folder of the programs, which also has the face files and the settings
    {sources}   tests/plugin
    {clips}     Mr. House's videos in the workspace: the ones for his big screen,
    {dam}       and the ones for his robot at Hoover Dam
    {here}      the test's own folder, for the films and pictures it makes
"""
from __future__ import annotations

from dataclasses import dataclass

ROBOTS = "robot_tests.exe"          # robots, and the screens that aren't Mr. House's big one
HOUSE = "house_tests.exe"           # Mr. House's videos
GLASS = "glass_tests.exe"
DECODER = "decoder_tests.exe"
UNITS = "unit_tests.exe"            # these need nothing but the program

# Voice files a made-up game plays: a line, how long it takes in seconds, another line of the same robot, and one of
# somebody else (Victor's; for Victor himself, one of the police).
VICTOR = ("vfreeformg_greeting_0010777c_1", "4.73", "vfreeformg_vfreeformgoodsp_00109c9e_1")
JANE = ("vdialoguel_marilynjaneatta_001547e3_1", "6.2", "vdialoguel_greeting_0011a9e7_1")
MARILYN = ("vdialoguel_greeting_000010b0_1", "8.1", "vdialoguel_marilyntopic01_00000dbc_1")
MARILYN_OF_TROOPER = ("outsidebet_marilyntopic01_00000811_1", "7.6", "outsidebet_marilyntopic03_00000813_1")
YES_MAN = ("vmqtops_greeting_001164f1_1", "5.5", "vmqtops_yesmanbenny_001164e6_1")
YES_MAN_ON_THE_BIG_SCREEN = ("vmqtops_greeting_00158263_1", "8.5", "vmqtops_greeting_001588db_2")
POLICE = ("vdialogues_greeting_0015d840_1", "3.85", "vdialogues_greeting_0015d828_2")
MUGGY = ("nvdlc03dia_greeting_000128f8_1", "4.0", "nvdlc03dia_nvdlc03dialogue_000128e8_1")
BERSERK = ("nvdlc03gen_hit_00015e77_1", "0.67", "nvdlc03gen_combattolost_00015e3f_1")
OF_THE_POLICE = "vdialoguethestrip_hello_00155468_1"
OF_A_WOMAN = "vdialoguee_ederadioconvers_0015fc76_1"
OF_A_WOMAN_OF_TROOPER = "outsidebet_golfinhabitantl_0000cae3_1"
OF_VICTOR = VICTOR[0]
OF_YES_MAN_AT_THE_DAM = "vmqtops_greeting_0015e496_1"

A_CLIP = "{clips}\\vdialoguemrhouse_greeting_00116b50_1.mp4"
A_LINE_AT_THE_DAM = ("vfreeformh_vfreeformhoover_00159b36_1", "10.0")


@dataclass(frozen=True)
class PluginTest:
    """One run of a test program."""

    name: str
    what: str                       # what it looks at, in a few words
    program: str
    arguments: tuple[str, ...]
    needs_videos: bool = False      # Mr. House's, from the workspace


def _with_voices(
    test: str, robot: str, voices: tuple[str, str, str], somebody_else: str = OF_VICTOR
) -> tuple[str, ...]:
    """The arguments of the tests in which a robot talks."""
    return test, robot, *voices, somebody_else


TESTS = (
    PluginTest(
        "solo-victor", "his face from the first look at him to the last", ROBOTS,
        _with_voices("solo", "victor", VICTOR, OF_THE_POLICE),
    ),
    PluginTest(
        "solo-jane", "the same for her, with Victor beside her", ROBOTS,
        _with_voices("solo", "jane", JANE, OF_A_WOMAN),
    ),
    PluginTest(
        "solo-marilyn", "the same for her, with Jane beside her", ROBOTS,
        _with_voices("solo", "marilyn", MARILYN, OF_A_WOMAN),
    ),
    PluginTest(
        "solo-marilyn-trooper", "the same with the voices of Trooper's Uncut Merge", ROBOTS,
        _with_voices("solo", "marilyn", MARILYN_OF_TROOPER, OF_A_WOMAN_OF_TROOPER),
    ),
    PluginTest("solo-yes-man", "the same for him", ROBOTS, _with_voices("solo", "yes-man", YES_MAN)),
    PluginTest(
        "solo-yes-man-screen", "Yes Man on the big screen", ROBOTS,
        _with_voices("solo", "yes-man-screen", YES_MAN_ON_THE_BIG_SCREEN),
    ),
    PluginTest(
        "group-police", "many police robots, one of them talks", ROBOTS, _with_voices("group", "police", POLICE),
    ),
    PluginTest("group-army", "many soldiers", ROBOTS, _with_voices("group", "army", POLICE)),
    PluginTest("group-muggy", "Muggy", ROBOTS, _with_voices("group", "muggy", MUGGY)),
    PluginTest("group-berserk", "the broken Securitrons", ROBOTS, _with_voices("group", "berserk", BERSERK)),
    PluginTest(
        "life-police", "they look at you, are alerted, hit, die, get another face; the menu", ROBOTS,
        _with_voices("life", "police", POLICE),
    ),
    PluginTest("life-army", "the same for the soldiers", ROBOTS, _with_voices("life", "army", POLICE)),
    PluginTest(
        "effects-police", "the settings of the effects, one by one", ROBOTS, _with_voices("effects", "police", POLICE),
    ),
    PluginTest("effects-army", "the same for the soldiers", ROBOTS, _with_voices("effects", "army", POLICE)),
    PluginTest(
        "effects-berserk", "the same for the broken Securitrons", ROBOTS, _with_voices("effects", "berserk", POLICE),
    ),
    PluginTest("smoke-army", "the smoke of many soldiers", ROBOTS, _with_voices("smoke", "army", POLICE)),
    PluginTest("smoke-muggy", "the steam of many Muggys", ROBOTS, _with_voices("smoke", "muggy", MUGGY)),
    PluginTest(
        "screen-damage-police", "cracks in the glass, and pulse weapons", ROBOTS,
        _with_voices("screen-damage", "police", POLICE),
    ),
    PluginTest(
        "screen-damage-army", "the same for the soldiers, who smoke", ROBOTS,
        _with_voices("screen-damage", "army", POLICE),
    ),
    PluginTest("glitches", "rolling pictures and dropping light, by chance and by the game", ROBOTS, ("glitches",)),
    PluginTest("house-console", "what moves on Mr. House's console", ROBOTS, ("house-console",)),
    PluginTest("death-screen", "the glass of a robot that dies", ROBOTS, ("death-screen",)),
    PluginTest("screen-keeper", 'Mr. House instead of "Connection Lost"', ROBOTS, ("screen-keeper",)),
    PluginTest("vegas-shaders", "textures are kept for Vegas Shaders, and used again", ROBOTS, ("vegas-shaders",)),
    PluginTest(
        "wrong-faces", "Jane and Marilyn, on whose screens another mod has put Victor", ROBOTS, ("wrong-faces",),
    ),
    PluginTest("cameras", "the security cameras in the penthouse", ROBOTS, ("cameras",)),
    PluginTest(
        "dam-screens", "Mr. House and Yes Man on the screens at Hoover Dam", ROBOTS,
        ("dam-screens", OF_YES_MAN_AT_THE_DAM), needs_videos=True,
    ),
    PluginTest(
        "video-screen", "Mr. House's videos on his robot at Hoover Dam", ROBOTS,
        ("video-screen", "{dam}", *A_LINE_AT_THE_DAM, "whole"), needs_videos=True,
    ),
    PluginTest(
        "fight-lines", "Victor's fight lines", ROBOTS,
        ("fight-lines", "{sources}\\robot_tests\\victor_fight_lines.txt"),
    ),
    PluginTest(
        "glass", "the curved glass", GLASS, ("{tests}\\ScreenPresence_Police.dat", A_CLIP), needs_videos=True,
    ),
    PluginTest(
        "house-lines", "Mr. House's videos keep step with his voice", HOUSE, ("lines", "{clips}"), needs_videos=True,
    ),
    PluginTest(
        "house-jumps", "a glitch hides the jump when he is interrupted", HOUSE, ("jumps", "{clips}"), needs_videos=True,
    ),
    PluginTest(
        "house-waits", "what he does while nobody talks to him", HOUSE, ("waits", "{clips}"), needs_videos=True,
    ),
    PluginTest(
        "house-folders", "clips without an order, and of different sizes", HOUSE, ("folders", "{clips}", "{dam}"),
        needs_videos=True,
    ),
    PluginTest(
        "decoder", "the pictures of a video, their times and their colours", DECODER, (A_CLIP,), needs_videos=True,
    ),
    PluginTest("units", "small parts: shuffled choices, the settings, the lists of clips, rolling pictures", UNITS, ()),
)

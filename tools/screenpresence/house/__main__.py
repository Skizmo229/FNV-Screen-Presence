# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The steps that make Mr. House's videos: python tools/sp.py house <step> [arguments]

Before the generator (HeyGen):
    script          every recorded line: what it says, who shows it, what follows it
    unheard         the lines that the game never plays
    speeches        his recordings, joined to speeches, or packed into pieces of up to a minute
    group           pieces put together by hand, with their requests to the generator
    portrait        the grey picture for the generator, and the table that puts the colour back
    to-make         what is still to be made, and what it costs

After it:
    cut             cuts videos into one clip for each line, with his rests
    square          the same clips for the square screens at Hoover Dam
    idle            the loop for when nobody talks to him
    mend-idle       takes the half blinks out of it
    still           the still pictures that belong to the idle
    late            finds the clips that begin with his eyes shut
    leads           finds out how long the game waits before each voice
    pauses          finds the moments at which he may rest between two sentences
    small-copies    the copies for the download

Checks, and what is needed only once:
    hands           finds hands in videos; --learn makes the pictures it needs
    stillness       measures how much his head moves
    way-back        measures how far he has to move back into the idle after each speech
    learn-blinks    keeps his own blinks for use in his rests

<step> --help says more about a step, docs/MAKING-VIDEOS.md about all of them.
"""
from __future__ import annotations

import argparse
import importlib
import sys
from collections.abc import Callable, Sequence
from pathlib import Path
from types import ModuleType

from .. import config
from .screens import ELIJAH, HOUSE, SCREENS, SQUARE_HOUSE_EYES
from .script import VOICES

CREDITS_A_MONTH = 600
EYES = {"house": HOUSE.eyes, "house-square": SQUARE_HOUSE_EYES, "elijah": ELIJAH.eyes}

Options = argparse.Namespace


def _part(name: str) -> ModuleType:
    """A module of this package. Each step loads its own, because PyTorch and SciPy take seconds."""
    return importlib.import_module(f".{name}", __package__)


class _Steps:
    """The steps, as argparse knows them."""

    def __init__(self, parser: argparse.ArgumentParser) -> None:
        self._parsers = parser.add_subparsers(
            prog=parser.prog, metavar="<step>", required=True, help=argparse.SUPPRESS
        )

    def add(self, name: str, summary: str, action: Callable[[Options], object]) -> argparse.ArgumentParser:
        """Adds a step; its arguments are added to what this returns."""
        parser = self._parsers.add_parser(name, description=summary)
        parser.set_defaults(action=action)
        return parser


def _add_steps_before(steps: _Steps) -> None:
    """What happens before the generator."""
    step = steps.add(
        "script",
        "Writes the table of somebody's recorded lines.",
        lambda options: _part("script").run(options.who, options.recordings),
    )
    step.add_argument("who", nargs="?", choices=list(VOICES), default="house", help="dam: his robot at Hoover Dam")
    step.add_argument("--recordings", action="store_true", help="also write every line as a WAV file (house/audio)")

    step = steps.add(
        "unheard",
        "Writes the table of the lines that the game never plays.",
        lambda options: _part("unheard").run(options.patches),
    )
    step.add_argument("patches", nargs="*", type=Path, metavar="patch.esm", help="plugins that change the game's one")

    step = steps.add(
        "speeches",
        "Joins his recordings to speeches, one piece for each.",
        lambda options: _part("speeches").run(SCREENS[options.screen], options.packed),
    )
    step.add_argument("screen", choices=list(SCREENS))
    step.add_argument("--packed", action="store_true", help="fill pieces of up to a minute with them")

    step = steps.add(
        "group",
        "Makes the pieces that the screen's table in data/house describes, with their requests.",
        lambda options: _part("grouping").run(SCREENS[options.screen]),
    )
    step.add_argument("screen", choices=[name for name, screen in SCREENS.items() if screen.grouping])

    step = steps.add(
        "portrait",
        "Makes the generator's picture and the tint tables.",
        lambda options: _part("portrait").run(options.who, options.picture),
    )
    step.add_argument("who", nargs="?", choices=("house", "elijah"), default="house")
    step.add_argument("--picture", type=Path, help="a sharper version of the game's texture, for house")

    step = steps.add(
        "to-make",
        "Lists the videos that are still to be made, with their requests and what they cost.",
        lambda options: _part("generator").run(options.credits, options.left),
    )
    step.add_argument("credits", nargs="?", type=int, default=CREDITS_A_MONTH, help="credits you get each month")
    step.add_argument("--left", type=int, help="credits you have left in this month")


def _cut(options: Options) -> None:
    """The step "cut"; it fails if a video or a line was left out."""
    cutting = _part("cutting")
    cut_options = cutting.Options(
        height=options.height,
        with_sound=not options.no_sound,
        rests_only=options.rests_only,
        ignore_hands=options.ignore_hands,
        jobs=max(1, options.jobs),
    )
    if not cutting.run(options.videos, options.target, SCREENS[options.screen], cut_options):
        sys.exit(1)


def _add_cut(steps: _Steps) -> None:
    """The step with the most arguments."""
    step = steps.add("cut", "Cuts videos into clips.", _cut)
    step.add_argument("videos", type=Path, help="a video, or a folder of them")
    step.add_argument("target", type=Path, help="the folder for the clips")
    step.add_argument("--screen", choices=list(SCREENS), default="lucky38")
    step.add_argument("--height", type=int, default=0, help="make the clips smaller, down to this height")
    step.add_argument("--no-sound", action="store_true", help="leave the sound out")
    step.add_argument("--rests-only", action="store_true", help="only make his rests again")
    step.add_argument("--ignore-hands", action="store_true", help="you looked at the video, and there are no hands")
    step.add_argument("--jobs", type=int, default=4, help="clips to encode at the same time")


def _add_idle(steps: _Steps) -> None:
    """The idle and what belongs to it."""
    step = steps.add(
        "idle",
        "Makes the idle from a video in which he only waits.",
        lambda options: _part("idle").make(options.target, options.video),
    )
    step.add_argument("target", type=Path, help="the file to write")
    step.add_argument("video", nargs="?", type=Path, help="without it: the newest idle*.mp4 among the generated ones")

    step = steps.add(
        "mend-idle",
        "Takes the half blinks out of an idle.",
        lambda options: _part("idle").mend(options.source, options.target),
    )
    step.add_argument("source", type=Path)
    step.add_argument("target", type=Path)

    step = steps.add(
        "still",
        "Makes the still pictures that belong to the idle.",
        lambda options: _part("still_picture").run(options.dam),
    )
    step.add_argument("--dam", action="store_true", help="for the robot at Hoover Dam instead of the big screen")


def _add_steps_after(steps: _Steps) -> None:
    """What happens after the generator."""
    _add_cut(steps)
    step = steps.add(
        "square",
        "Makes square clips from clips that were cut for hoover_dam or power_plant, and from the idle.",
        lambda options: _part("square_screens").run(options.source, options.target),
    )
    step.add_argument("source", type=Path, help="the folder with those clips, and with a copy of _idle.mp4")
    step.add_argument("target", type=Path, help="the folder for the square clips")
    _add_idle(steps)

    step = steps.add(
        "late",
        "Writes _late.txt: the clips that begin with his eyes shut.",
        lambda options: _part("eyes").write_late(options.clips, EYES[options.eyes]),
    )
    step.add_argument("clips", type=Path, help="the folder of clips")
    step.add_argument("--eyes", choices=list(EYES), default="house", help="whose eyes; house-square: at Hoover Dam")

    step = steps.add(
        "leads",
        "Writes _lead.txt: how long the game waits before each voice.",
        lambda options: _part("leads").run(options.clips),
    )
    step.add_argument("clips", nargs="*", type=Path, help="folders of clips; without them all three of the workspace")

    step = steps.add(
        "pauses",
        "Writes _pause.txt: when he may rest between two sentences.",
        lambda options: _part("pauses").run(options.clips, EYES[options.eyes]),
    )
    step.add_argument("clips", type=Path, help="the folder of clips")
    step.add_argument("--eyes", choices=list(EYES), default="house", help="whose eyes; house-square: at Hoover Dam")

    step = steps.add(
        "small-copies",
        "Makes the copies for the download. It can be stopped, and goes on where it was.",
        lambda options: _part("small_copies").run(options.first),
    )
    step.add_argument("--first", type=int, metavar="N", help="only the first N clips, to try it out")


def _add_checks(steps: _Steps) -> None:
    """The checks, and what is needed only once."""
    step = steps.add(
        "hands",
        "Says when hands are in these videos.",
        lambda options: _part("hands").run(options.videos, ELIJAH if options.elijah else HOUSE, options.learn),
    )
    step.add_argument("videos", nargs="+", type=Path)
    step.add_argument("--learn", action="store_true", help="make the pictures it needs, from videos without hands")
    step.add_argument("--elijah", action="store_true", help="for Father Elijah's portrait")

    step = steps.add(
        "stillness",
        "Measures how much his head moves in these clips.",
        lambda options: _part("stillness").run(options.clips),
    )
    step.add_argument("clips", nargs="+", type=Path)

    step = steps.add(
        "way-back",
        "Measures how far he has to move back into the idle after each speech.",
        lambda options: _part("way_back").run(options.table, options.clips),
    )
    step.add_argument("table", type=Path, help="the .csv file to write")
    step.add_argument("--clips", type=Path, help="the folder of clips; without it that of the big screen")

    steps.add(
        "learn-blinks",
        "Makes the library of his blinks from the videos that data/house/blinks.json names.",
        lambda _options: _part("blinks").learn(),
    )


def main(arguments: Sequence[str] | None = None) -> None:
    """Runs one step."""
    parser = argparse.ArgumentParser(
        prog="python tools/sp.py house",
        usage="%(prog)s <step> [arguments]",
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    steps = _Steps(parser)
    _add_steps_before(steps)
    _add_steps_after(steps)
    _add_checks(steps)
    options = parser.parse_args(arguments)
    options.action(options)


if __name__ == "__main__":
    try:
        main()
    except config.NotConfigured as problem:
        raise SystemExit(str(problem)) from None

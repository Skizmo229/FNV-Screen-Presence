# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The command line of the listening tools: python tools/sp.py lips <step> <face>.

The package's own text (__init__.py), which --help shows, says what the steps do and in which order. The table STEPS
says which module does each of them. What they have in common:

    packages        imports what only these tools need
    work_files      the files that the steps hand to each other
    lexicon         the words of the script in sounds
    sound_levels    how loud a recording is, and in which part of the sound
    speech_models   the large models: loading them, and what they need to see of a recording
    detector        tells which sound is spoken in a moment
    fitting         the best way through the sounds of the script
    mouth_fit       which sounds a mouth can be seen with
"""
from __future__ import annotations

import argparse
import importlib
import sys
from collections.abc import Sequence

from .. import config, lips
from ..faces.characters import CHARACTERS, SPEAKING
from .packages import MissingPackage
from .work_files import MissingStep

# {step: (module, function, arguments besides the face)}. A step is imported when it's used, so that a package which
# only one of them needs isn't missed by the others.
STEPS = {
    "words": ("words", "transcribe"),
    "hear": ("hearing", "hear", "slower"),
    "locate": ("locating", "locate"),
    "align": ("aligning", "align"),
    "finish": ("finishing", "finish"),
    "listen": ("listening", "listen"),
    "check": ("checking", "check", "details"),
    "picture": ("picture", "picture", "lines"),
    "repair": ("repairing", "repair"),
    "second-opinion": ("second_opinion", "second_opinion"),
}


def _parser() -> argparse.ArgumentParser:
    """The arguments of each step."""
    parser = argparse.ArgumentParser(
        prog="python tools/sp.py lips",
        description=lips.__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    steps = parser.add_subparsers(dest="step", required=True, metavar="step")

    def add(name: str, summary: str) -> argparse.ArgumentParser:
        """Adds a step, with the face it's for."""
        step = steps.add_parser(name, help=summary)
        step.add_argument("face", choices=SPEAKING)
        return step

    add("words", "when each word is heard")
    add("hear", "what the large model hears").add_argument(
        "--slower", action="store_true", help="play the recordings slower and lower, for a high voice"
    )
    add("locate", "where each word of the script is")
    add("align", "every sound of the script, fitted to the recording")
    add("finish", "writes sounds.json")
    add("listen", "what is heard but isn't in the script")
    add("check", "what a viewer would notice").add_argument("--details", action="store_true", help="list every place")
    add("picture", "the recording and its sounds as a picture").add_argument(
        "lines", nargs="+", metavar="line[:from:to]", help="which lines, or parts of them in seconds"
    )
    add("repair", "writes better_lips.json")
    add("second-opinion", "judges better_lips.json with another detector")
    return parser


def run(args: argparse.Namespace) -> None:
    """Runs one step."""
    module, function, *names = STEPS[args.step]
    step = getattr(importlib.import_module(f".{module}", __package__), function)
    step(CHARACTERS[args.face], *(getattr(args, name) for name in names))


def main(arguments: Sequence[str] | None = None) -> None:
    """The program. arguments: those behind its name, if they don't come from the command line."""
    args = _parser().parse_args(arguments)
    try:
        run(args)
    except (MissingPackage, MissingStep, config.NotConfigured) as error:
        sys.exit(str(error))


if __name__ == "__main__":
    main()

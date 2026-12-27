# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Pages on which every line can be watched and judged before it goes into the game: python tools/sp.py review <step>

    make <who> [<line> ...]     films what has changed and writes the page into build/review/<who>
    serve                       shows the pages on this computer and saves the notes in the workspace
    approve <who>               takes the verdicts "right" over, and says what still needs work
    words                       finds out when Mr. House says each word, for his page

<who> is one of the drawn faces, or house. docs/JUDGING-LINES.md explains all of it.
"""
from __future__ import annotations

import argparse
import importlib
from collections.abc import Sequence
from pathlib import Path
from types import ModuleType

from ..lips.packages import MissingPackage
from ..packaging import NotReady
from .occasions import DRAWN_FACES
from .occasions.house import WHO as HOUSE
from .server import PORT, serve

PEOPLE = (*DRAWN_FACES, HOUSE)


def _part(name: str) -> ModuleType:
    """A module of this package. Each step loads its own, because the drawing code takes seconds to load."""
    return importlib.import_module(f".{name}", __package__)


def _make(options: argparse.Namespace) -> None:
    """The step "make"."""
    if options.who != HOUSE:
        site = _part("drawn_lines").make_site(DRAWN_FACES[options.who], options.lines, options.beside)
    elif options.beside:
        raise NotReady("only drawn faces can be compared with an older face file")
    else:
        site = _part("house_lines").make_site(options.lines)
    site.write()


def _parser() -> argparse.ArgumentParser:
    """The steps and their arguments."""
    parser = argparse.ArgumentParser(
        prog="python tools/sp.py review", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    steps = parser.add_subparsers(metavar="step", required=True)

    step = steps.add_parser("make", help="films what has changed and writes a page")
    step.add_argument("who", choices=PEOPLE)
    step.add_argument("lines", nargs="*", metavar="line", help="film only these; for Mr. House also pieces, like h12")
    step.add_argument("--beside", type=Path, metavar="FILE",
                      help="an older face file: lines that are different there are shown side by side")
    step.set_defaults(run=_make)

    step = steps.add_parser("serve", help="shows the pages and saves the notes")
    step.add_argument("--port", type=int, default=PORT, help=f"usually {PORT}")
    step.set_defaults(run=lambda options: serve(options.port))

    step = steps.add_parser("approve", help="takes over what was judged right, and says what needs work")
    step.add_argument("who", choices=PEOPLE)
    step.add_argument("notes", nargs="?", type=Path, help="a file with notes, if they aren't those in the workspace")
    step.set_defaults(run=lambda options: _part("approve").approve(options.who, options.notes))

    step = steps.add_parser("words", help="when Mr. House says each word")
    step.add_argument("clips", nargs="*", metavar="clip", help="listen to these again; usually to those that are new")
    step.set_defaults(run=lambda options: _part("house_words").run(options.clips))
    return parser


def main(arguments: Sequence[str] | None = None) -> None:
    """Does a step. arguments: those behind the program's name, if they don't come from the command line."""
    options = _parser().parse_args(arguments)
    try:
        options.run(options)
    except MissingPackage as problem:
        raise SystemExit(str(problem)) from None


if __name__ == "__main__":
    main()

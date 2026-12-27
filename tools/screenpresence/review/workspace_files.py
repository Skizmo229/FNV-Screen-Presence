# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Where the pages and their films are, and what the workspace remembers about judging: review/<who>/ in it.

    notes.json      what was written on the page: {"notes": {"<line>@<take>": note}, "rounds": {"all": general note}}
    takes.json      {line: [take, how it was acted when the take began]}; takes.py
    judged.json     {line: [take, version of the film]} as each line was when it was last judged; takes.py
    answers.json    {line: what the page says back about it: what was changed after a note, or a question}, by hand
    trials.json     {line: another way of acting it, to be compared}, by hand; pairs.py

Only for Mr. House:
    approved.json   {line: take} of the lines that were judged right. (Those of a drawn face are in faces/<who>/.)
    waits.json      {line: number} of the waits that were made again, raised by hand each time; house_takes.py
    word_times.json {voice file: when each word of its script starts}; house_words.py
"""
from __future__ import annotations

from pathlib import Path

from .. import config

SITES = config.BUILD / "review"             # one folder for each page: all that a web server needs
FILMS = config.BUILD / "review_films"       # every line's film by itself, so that only what has changed is filmed

NOTES = "notes.json"
TAKES = "takes.json"
JUDGED = "judged.json"
ANSWERS = "answers.json"
TRIALS = "trials.json"
APPROVED = "approved.json"
WAITS = "waits.json"
WORD_TIMES = "word_times.json"


def memory(who: str) -> Path:
    """The workspace's folder about somebody's lines."""
    return config.workspace() / "review" / who

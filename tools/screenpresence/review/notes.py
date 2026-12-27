# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The notes of a page: the verdict on each line and what was written about it, as page/js/notes.js makes them.

notes.json holds two collections, as a page on the web has them in its database:

    {"notes": {"10b19f_2@3eaa3c88": {"line": "10b19f_2", "take": "3eaa3c88", "choice": "fix", "text": "...", ...}},
     "rounds": {"all": {"text": "what goes for all lines", "updated": "..."}}}
"""
from __future__ import annotations

import json
import re
import threading
from dataclasses import dataclass
from pathlib import Path
from typing import Any

from ..json_files import read_json, replace_text

RIGHT, SMALL_FLAW, NEEDS_FIX = "good", "minor", "fix"       # the verdicts, as they are saved
NOTES, ROUNDS = "notes", "rounds"                           # the collections
GENERAL = "all"                                             # the only entry of ROUNDS
ID = re.compile(r"[0-9A-Za-z_@.-]{1,120}")


@dataclass(frozen=True)
class Note:
    """What was said about a take of a line."""

    choice: str = ""            # a verdict, or nothing yet
    text: str = ""
    version: str = ""           # "first" or "second", if two were compared: the one that was chosen


@dataclass(frozen=True)
class Notes:
    """All notes of a page."""

    by_id: dict[str, Note]      # ReviewLine.note_id says which one belongs to a line
    general: str = ""


def parse_notes(contents: dict[str, Any]) -> Notes:
    """The contents of a notes.json."""
    by_id = {
        note_id: Note(note.get("choice") or "", (note.get("text") or "").strip(), note.get("version") or "")
        for note_id, note in contents.get(NOTES, {}).items()
    }
    return Notes(by_id, contents.get(ROUNDS, {}).get(GENERAL, {}).get("text", "").strip())


class NotesFile:
    """notes.json while a page writes into it. Several requests may come at once."""

    def __init__(self, path: Path) -> None:
        self._path = path
        self._lock = threading.Lock()

    def read(self) -> dict[str, dict[str, Any]]:
        """Everything in it."""
        with self._lock:
            return {NOTES: {}, ROUNDS: {}} | read_json(self._path)

    def put(self, collection: str, entry_id: str, entry: dict[str, Any] | None) -> None:
        """Saves an entry, or removes it if it is None."""
        if collection not in (NOTES, ROUNDS) or not ID.fullmatch(entry_id):
            raise ValueError(f"{collection}/{entry_id} is no place for a note")
        with self._lock:
            contents = {NOTES: {}, ROUNDS: {}} | read_json(self._path)
            if entry is None:
                contents[collection].pop(entry_id, None)
            else:
                contents[collection][entry_id] = entry
            replace_text(self._path, json.dumps(contents, ensure_ascii=False, indent=1) + "\n")

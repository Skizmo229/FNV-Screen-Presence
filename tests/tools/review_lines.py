# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Made-up lines and folders for the tests of screenpresence.review."""
from __future__ import annotations

import contextlib
import io
import tempfile
import unittest
from pathlib import Path
from typing import Any
from unittest import mock

from screenpresence import config
from screenpresence.review import approve, films, house_films, mood_grid, site, workspace_files
from screenpresence.review.page_data import LaneMark, Pair, ReviewLine, Stretch, WordStart


def review_line(number: int, **changes: Any) -> ReviewLine:
    """A line with this number, and a few of its fields different from the usual ones."""
    values = {
        "id": f"{number:x}_1",
        "number": number,
        "tab": "talk",
        "cue": "You: Yes?",
        "text": "One two.",
        "take": f"take{number}",
        "version": "film1",
        "seconds": 3.0,
        "voice_ends_s": 1.8,
        "words": (WordStart(0.5, "One"), WordStart(1.0, "two.")),
        "lane": (LaneMark(0.48, "happy"),),
    }
    return ReviewLine(**(values | changes))


def made_up_pair(current: str) -> Pair:
    """Two versions of a line."""
    return Pair("Before", "Now", current, "mark", (Stretch(1.0, 1.1),), (Stretch(0.3, 1.8),), (), (0.0, 0.0, 1.0))


class ReviewFolders(unittest.TestCase):
    """A test with an empty workspace and an empty build folder. What the tools print goes into self.printed."""

    def setUp(self) -> None:
        self.printed = io.StringIO()
        redirected = contextlib.redirect_stdout(self.printed)
        redirected.__enter__()
        self.addCleanup(redirected.__exit__, None, None, None)
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name).resolve()
        self.sites = self.folder / "review"
        self.memory = self.folder / "workspace" / "review"
        self.memory.mkdir(parents=True)
        self.replace(config, "workspace", lambda: self.folder / "workspace")
        for module in (approve, site, workspace_files):
            self.replace(module, "SITES", self.sites)
        for module in (films, house_films, mood_grid, workspace_files):
            self.replace(module, "FILMS", self.folder / "films")

    def replace(self, target: object, name: str, value: object) -> None:
        """Puts something else there for as long as the test runs."""
        patch = mock.patch.object(target, name, value)
        patch.start()
        self.addCleanup(patch.stop)

    def write(self, path: Path, content: bytes) -> Path:
        """Makes a file and the folders it is in."""
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content)
        return path

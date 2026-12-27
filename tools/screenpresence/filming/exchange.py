# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""How a small file is written that another program (the game, OBS) is waiting for."""
from __future__ import annotations

import os
import time
from pathlib import Path

TRIES = 200
BETWEEN_TRIES_S = 0.01


def write_at_once(path: Path, text: str) -> None:
    """Writes the file in one go, so that nobody reads half of it."""
    draft = path.with_name(path.name + ".new")
    path.parent.mkdir(parents=True, exist_ok=True)
    draft.write_text(text, encoding="utf-8", newline="")
    for _ in range(TRIES):
        try:
            os.replace(draft, path)
            return
        except PermissionError:         # somebody is reading the old one
            time.sleep(BETWEEN_TRIES_S)
    raise RuntimeError(f"can't write {path}")

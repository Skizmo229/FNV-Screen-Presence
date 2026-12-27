# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""ScreenPresence.ini: reads the usual values from it, and writes the two kinds of it that are needed.

The repository's plugin/ScreenPresence/ScreenPresence.ini has every setting. Players get it without the keys and sounds
for testing. For a test it also names the folders of the workspace, where Mr. House's videos are.
"""
from __future__ import annotations

import re
from collections.abc import Mapping
from pathlib import Path

from .. import config
from . import settings

NAME = "ScreenPresence.ini"
SECTION = "ScreenPresence"
SETTINGS_FILE = config.PLUGIN / NAME
SETTING_LINE = re.compile(r"^(\w+)=(.*?)[ \t]*$", re.MULTILINE)

# where the workspace has what these settings name
WORKSPACE_FOLDERS = {
    "ClipDir": "house/clips",
    "DamClipDir": "house/dam/clips",
    "ElijahFountainClipDir": "house/elijah/fountain/clips",
    "ElijahVaultClipDir": "house/elijah/vault/clips",
    "DamScreensClipDir": "house/dam/screens",
    "AudioDir": "house/audio",
}


KEYS_FOR_TESTING = {"PlayKey": "121", "StopKey": "122"}      # F10 and F11


def read_text() -> str:
    """The repository's settings file."""
    return SETTINGS_FILE.read_text(encoding="ascii")


def values_in(text: str) -> dict[str, str]:
    """{key: value} of a settings file, in its order."""
    return dict(SETTING_LINE.findall(text))


def usual_values() -> dict[str, str]:
    """{key: value} of the repository's settings file, once it is sure that the table of settings has the same keys."""
    values = values_in(read_text())
    settings.check(values)
    return values


def for_players(text: str) -> str:
    """The file without the settings for testing, and without the comment right above each of them."""
    testing = {setting.key for setting in settings.FILE_SETTINGS if setting.for_testing}
    kept: list[str] = []
    for line in text.splitlines():
        match = SETTING_LINE.match(line)
        if not match or match.group(1) not in testing:
            kept.append(line)
            continue
        while kept and kept[-1].startswith(";"):
            kept.pop()
    return "\n".join(kept) + "\n"


def for_testing(text: str, folders: Mapping[str, Path]) -> str:
    """The file with the keys for testing, and with these folders instead of the ones inside the mod."""
    changes = {**KEYS_FOR_TESTING, **folders}

    def changed(match: re.Match[str]) -> str:
        """The line of a setting, with its other value if it has one."""
        key, value = match.groups()
        return f"{key}={changes.get(key, value)}"

    return SETTING_LINE.sub(changed, text)


def workspace_folders(workspace: Path) -> dict[str, Path]:
    """The folders for for_testing: Mr. House's videos and voices in the workspace."""
    return {key: workspace / folder for key, folder in WORKSPACE_FOLDERS.items()}


def write(path: Path, text: str) -> None:
    """Writes a settings file as Windows reads it: its own line ends, and its own code page for the folders."""
    path.write_text(text, encoding="mbcs", newline="\r\n")

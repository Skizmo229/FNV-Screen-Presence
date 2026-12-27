# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Records the game's window with its sound, started and stopped from Python, with a separate copy of OBS.

    recorder = Recorder().open()        starts OBS; attach() goes on with one that is running already
    recorder.start()
    file = recorder.stop()              an .mkv: H.264, 60 pictures a second, the sound uncompressed
    recorder.close()

obs_control.lua, which runs in OBS, gets the orders through small files. The picture comes straight from the game's own
drawing, so other windows, messages and the mouse are never in it, and the sound is only the game's.
"""
from __future__ import annotations

import time
from pathlib import Path

from ..packaging import NotReady
from . import HEIGHT, WIDTH, folders, obs_settings, windows
from .exchange import write_at_once
from .windows import Size

GAME = "FalloutNV.exe"
OPTIONS = (
    "--portable", "--multi", "--disable-shutdown-check", "--disable-updater", "--disable-missing-files-check",
)
LOOK_EVERY_S = 0.02
READY_WITHIN_S = 60
RECORDS_WITHIN_S = 10
STOPS_WITHIN_S = 30
CLOSES_WITHIN_S = 12


class Recorder:
    """A copy of OBS that records."""

    def __init__(self) -> None:
        self._order = folders.control() / "order.txt"
        self._answer = folders.control() / "answer.txt"
        self._process_file = folders.control() / "obs.pid"
        self._program = obs_settings.program()
        self._process = 0
        self._orders = 0            # how many it has been given

    def open(self) -> Recorder:
        """Starts OBS."""
        obs_settings.set_up(GAME, Size(WIDTH, HEIGHT))
        folders.raw().mkdir(parents=True, exist_ok=True)
        self._order.unlink(missing_ok=True)
        self._answer.unlink(missing_ok=True)
        self._process = windows.start_hidden([str(self._program), *OPTIONS], self._program.parent)
        self._process_file.write_text(str(self._process), encoding="ascii")
        self._orders = 0
        try:
            self._wait_for("ready", READY_WITHIN_S)
        except Exception:
            self.close()
            raise
        return self

    def attach(self) -> Recorder:
        """Goes on with the OBS that an earlier command has started."""
        try:
            self._process = int(self._process_file.read_text(encoding="ascii"))
        except (OSError, ValueError):
            self._process = 0
        if not self._runs():
            raise NotReady("the copy of OBS is not running: python tools/sp.py film start")
        if self._order.exists():
            self._orders = int(self._order.read_text(encoding="utf-8").split()[0])
        return self

    def start(self) -> None:
        """Starts a recording."""
        self._give("start", "recording", RECORDS_WITHIN_S)

    def stop(self) -> Path:
        """Ends the recording; its file."""
        file = Path(self._give("stop", "stopped", STOPS_WITHIN_S))
        if not file.is_file():      # an OBS that doesn't say which one: the newest
            file = max(folders.raw().iterdir(), key=lambda path: path.stat().st_mtime)
        return file

    def close(self) -> None:
        """Closes OBS as with the mouse, so that it ends what it is writing; by force only if it doesn't."""
        if not self._process or not self._runs():
            return
        for window in windows.windows_of(self._process):
            windows.close_window(window)
        end = time.monotonic() + CLOSES_WITHIN_S
        while self._runs() and time.monotonic() < end:
            time.sleep(0.1)
        if self._runs():
            windows.end_process(self._process, by_force=True)

    def _runs(self) -> bool:
        """Whether the process is still our OBS: Windows gives a number to another program once it is free."""
        program = windows.program_of(self._process)
        return program is not None and program.exists() and program.samefile(self._program)

    def _give(self, order: str, answer: str, seconds: float) -> str:
        """Gives an order, and waits until it is carried out."""
        self._orders += 1
        write_at_once(self._order, f"{self._orders} {order}\n")
        return self._wait_for(answer, seconds)

    def _wait_for(self, answer: str, seconds: float) -> str:
        """Waits until OBS answers the last order with this word; what comes after it."""
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if not self._runs():
                raise RuntimeError(f"OBS has ended, see {obs_settings.log_folder()}")
            try:
                number, word, *rest = self._answer.read_text(encoding="utf-8").strip().split(" ", 2)
                if int(number) == self._orders and word == answer:
                    return rest[0] if rest else ""
            except (OSError, ValueError):       # it is being written
                pass
            time.sleep(LOOK_EVERY_S)
        raise RuntimeError(f"OBS did not answer '{answer}' within {seconds} s, see {obs_settings.log_folder()}")

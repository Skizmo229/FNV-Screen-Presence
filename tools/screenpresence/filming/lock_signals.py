# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The signals between the filming and the program that keeps keyboard and mouse away (input_lock.py): small files.

Four things are said this way: the lock is closed; the filming is over, so open it; the owner of the computer has asked
for it back; and the lock has failed. After the last two everything stops, and above all nothing pulls the game in front
again.
"""
from __future__ import annotations

from enum import StrEnum

from ..packaging import NotReady
from . import folders
from .exchange import write_at_once


class OwnerStopped(Exception):
    """The owner wants the computer back."""


class LockFailed(NotReady):
    """Keyboard and mouse can't be kept away. The message says why."""


class Signal(StrEnum):
    """The names of the files."""

    LOCKED = "lock.closed"                  # by the lock, as long as it is closed
    LOCK_FAILED = "lock.failed"             # by the lock, with the reason in it
    OWNER_STOPPED = "owner.stopped"         # by the lock, when somebody has used one of the ways out
    OPEN_LOCK = "lock.open"                 # by the filming


def is_set(signal: Signal) -> bool:
    """Whether a signal is there."""
    return (folders.control() / signal).exists()


def give(signal: Signal, text: str = "") -> None:
    """Gives a signal, with this text in it."""
    write_at_once(folders.control() / signal, text)


def clear(*signals: Signal) -> None:
    """Takes signals back."""
    for signal in signals:
        (folders.control() / signal).unlink(missing_ok=True)


def stop_if_needed() -> None:
    """Raises OwnerStopped or LockFailed. For everything that waits or that touches the game's window."""
    if is_set(Signal.OWNER_STOPPED):
        raise OwnerStopped
    if is_set(Signal.LOCK_FAILED):
        reason = (folders.control() / Signal.LOCK_FAILED).read_text(encoding="utf-8")
        raise LockFailed(f"keyboard and mouse can't be locked: {reason}")

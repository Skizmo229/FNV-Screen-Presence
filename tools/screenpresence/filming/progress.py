# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Says what is going on, with the time: filming takes minutes, and what went wrong is looked up afterwards."""
from __future__ import annotations

import time


def report(*words: object) -> None:
    """Prints a line at once."""
    print(time.strftime("%H:%M:%S"), *words, flush=True)

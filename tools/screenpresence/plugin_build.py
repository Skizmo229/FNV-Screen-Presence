# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Compiles the plugin, its test programs and the small tools: runs plugin/ScreenPresence/build.ps1.

    python tools/sp.py build                    everything
    python tools/sp.py build -Target Plugin     only ScreenPresence.dll
    python tools/sp.py build --help             the script's own help, with all its parameters
"""
from __future__ import annotations

import subprocess
from collections.abc import Sequence

from . import config

SCRIPT = config.PLUGIN / "build.ps1"
POWERSHELL = ("powershell", "-NoProfile", "-ExecutionPolicy", "Bypass")


def main(arguments: Sequence[str] = ()) -> None:
    """Runs the script with these parameters; ends the program if it fails."""
    if arguments and arguments[0] in ("-h", "--help"):
        command = [*POWERSHELL, "-Command", f"Get-Help -Detailed '{SCRIPT}'"]
    else:
        command = [*POWERSHELL, "-File", str(SCRIPT), *arguments]
    code = subprocess.run(command, check=False).returncode
    if code:
        raise SystemExit(code)

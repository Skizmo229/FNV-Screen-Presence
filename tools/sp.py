# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The command line of the project: python tools/sp.py --help lists what it can do. See screenpresence/cli.py."""
from __future__ import annotations

import sys

if sys.version_info < (3, 11):
    raise SystemExit(f"These tools need Python 3.11 or newer. This is {sys.version.split()[0]}.")

from screenpresence import cli

if __name__ == "__main__":
    cli.main()

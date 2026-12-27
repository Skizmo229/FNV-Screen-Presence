# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The packages that only the listening tools need. They are imported when a step uses them.

    python -m pip install torch transformers faster-whisper
"""
from __future__ import annotations

import importlib
import os
from types import ModuleType

PACKAGES = {
    "torch": "torch",
    "transformers": "transformers",
    "faster_whisper": "faster-whisper",
    "tokenizers": "tokenizers",
}


class MissingPackage(RuntimeError):
    """A package that a step needs isn't installed. The message says which."""


def need(module: str) -> ModuleType:
    """Imports one of the optional packages."""
    os.environ.setdefault("TF_CPP_MIN_LOG_LEVEL", "3")     # one of them talks a lot while it's loaded
    try:
        return importlib.import_module(module)
    except ImportError as error:
        package = PACKAGES[module.split(".")[0]]
        raise MissingPackage(f"this step needs {package}: python -m pip install {package}") from error

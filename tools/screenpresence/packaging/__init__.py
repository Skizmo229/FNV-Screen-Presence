# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""From the built plugin and the drawn faces to a mod that can be installed.

    settings        the table of all settings: what they are called in the menu, what they do, what values they take
    settings_file   ScreenPresence.ini, as a player gets it and as tests need it
    menu            writes the settings menu of the game
    settings_doc    writes docs/SETTINGS.md
    cameras         writes the pictures of the security cameras in the penthouse
    mod_folder      puts the mod together in one folder
    videos          Mr. House's videos for the second download, and whether they are complete
    private_names   finds folders and names of this computer in files that are about to be published
    package         writes the downloads and tries them out
    install         installs the mod into Mod Organizer 2 for a test
    mod_organizer   what that has to know about Mod Organizer: its folders, and the files of a profile
"""
from __future__ import annotations


class NotReady(RuntimeError):
    """Something a tool needs is missing, out of date or wrong. The message says what, and what to do."""

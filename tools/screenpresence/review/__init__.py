# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Judging lines: pages on which every line can be watched and judged before it goes into the game.

`python tools/sp.py review` lists the steps; docs/JUDGING-LINES.md explains how they are used.

What a page shows:
    page_data           what a page is told, about itself and about every line
    site                writes a page into build/review/<who>
    page/               the page itself: HTML, CSS and JavaScript, the same for everybody
    occasions/          the tabs of each page, and when each line is said
    takes               which way of acting a line a verdict belongs to, and what is new
The drawn faces:
    face_review         what has to be known about a face to show its lines
    drawn_lines         makes the page of a face
    films               films its lines
    live_drawing        has the plugin's own code draw them
    face_file_lines     reads lines out of a face file, to compare two of them
    pairs               two versions of a line, side by side
    mood_grid           the small faces to pick a mood from
Mr. House:
    house_lines         makes his page
    house_takes         which generated video each line comes from
    house_films         his clips with their voices and waits
    house_words         when he says each word
Judging:
    server              shows the pages on this computer and saves the notes
    notes               the notes as they are saved
    approve             takes the verdicts over
    workspace_files     where everything is, and what the workspace remembers
"""

# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Finds out when a voice makes which sound, for the mouths of the Securitrons.

The game's lip files are often a little early or late, and sometimes miss words. Here the script's sounds are fitted to
the recording instead: the hearing half of a large speech recognition model listens to every line, a small detector
learns from voices that are done what each sound is like for it, and the best way through the script's sounds is found.

    python tools/sp.py lips <step> <face>

For a new face, in this order. Its moods.txt and lexicon.txt can be written meanwhile; `align` needs the lexicon.

    words            when each word is heard; writes words.json
    hear             what the large model hears, every 0.02 s; also needed once for each face that is done, the teachers
    locate           where each word of the script is
    align            every sound of the script, fitted to the recording
    finish           puts the edges of the sounds right and writes sounds.json
    listen           what is heard but isn't in the script: groans, cheering, other words. What matters of it is written
                     into sounds_by_hand.json by hand; `finish` leaves those lines alone
    check            what a viewer would notice: mouths that fit no sound, shut while it's loud, open while it's silent
    picture          the recording of a line as a picture, with its sounds underneath

For a face whose lips were judged good, `align` and `finish` would change too much. There, only what clearly contradicts
the voice is replaced, single drawings of the mouth:

    repair           writes better_lips.json; needs hear, locate and align (not finish)
    second-opinion   asks a detector that had no part in it

The game's dialogue can be read from words.json, sounds.json, sounds_by_hand.json and heard_otherwise.json. So they are
in the workspace, faces/<name>, and never in the repository. better_lips.json is in data/faces/<name>.

The steps need packages that nothing else here needs (packages.py names them). `hear`, `locate`, `align`, `listen` and
`second-opinion` need a GPU that PyTorch can use. The models are loaded from the Hugging Face hub the first time (about
5 GB), and what the steps hand to each other fills up to 1 GB in the workspace's lips folder. All of that can be deleted
afterwards.
"""

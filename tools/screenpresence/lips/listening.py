# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The step `listen`: what is heard in the recordings that isn't in the script.

The large speech model writes down every line by itself, and the detector of `align` names sounds without knowing the
words. Where both differ from the script, somebody has to listen: groans, sobs and cheering belong into
sounds_by_hand.json, other words into heard_otherwise.json, both in the workspace.
"""
from __future__ import annotations

import difflib
import re
from collections.abc import Sequence
from typing import Any

import numpy as np

from ..faces.acting.character import Character
from ..faces.acting.lines import Line, read_lines
from ..faces.acting.script import NOISE, Sound, plain_word
from . import speech_models, work_files
from .aligning import split_words
from .detector import UNKNOWN, labels_of
from .fitting import NO_WORD, SCORE_WEIGHT, seconds_of
from .lexicon import SILENCE, all_sounds
from .packages import need
from .sound_levels import MOMENT_SECONDS
from .speech_models import END_TOKEN, LARGE

LONGEST_ANSWER = 110            # tokens
ANOTHER_WORD = 0.5              # words that are less alike than this are different
SHORT_WORDS = 3                 # letters: such words are often misheard, so one instead of another doesn't count
CHANGE_COST = 2.2               # of going from one sound to the next, when the script isn't known
BAD_FIT = 2.2                   # how much less than the best sound those of a word fit, for it to be listed


def _written_down(loaded: Any, tokenizer: Any, line: Line) -> str:
    """What the speech model hears by itself."""
    torch = need("torch")
    encoded = loaded.model.encoder(speech_models.mel_spectrum(line, LARGE))
    tokens: list[int] = []
    remembered = None
    given = torch.tensor([LARGE.start_tokens]).cuda()
    for _ in range(LONGEST_ANSWER):
        result = loaded(
            encoder_outputs=encoded, decoder_input_ids=given, past_key_values=remembered, use_cache=True
        )
        remembered = result.past_key_values
        token = int(result.logits[0, -1].argmax())
        if token >= END_TOKEN:
            break
        tokens.append(token)
        given = torch.tensor([[token]]).cuda()
    return tokenizer.decode(tokens)


def _plain_words(text: str) -> list[str]:
    """The words of a text as they are compared."""
    return [plain_word(word) for word in re.sub(r"[-\u2026]|\.{2,}", " ", text).split() if plain_word(word)]


def differences(script: str, heard: str) -> list[str]:
    """Where other words are heard than the script has: "[two words before] script => heard"."""
    written, spoken = _plain_words(script), _plain_words(heard)
    found = []
    matcher = difflib.SequenceMatcher(None, written, spoken, autojunk=False)
    for kind, start, end, heard_start, heard_end in matcher.get_opcodes():
        old, new = written[start:end], spoken[heard_start:heard_end]
        if kind == "equal" or difflib.SequenceMatcher(None, "".join(old), "".join(new)).ratio() >= ANOTHER_WORD:
            continue
        if len(old) == len(new) and len("".join(old)) <= SHORT_WORDS:
            continue
        before = " ".join(written[max(0, start - 2):start])
        found.append(f"[{before}] {' '.join(old) or '-'} => {' '.join(new) or '-'}")
    return found


def sounds_without_script(log_likely: np.ndarray, prior: np.ndarray) -> list[Sound]:
    """The likeliest row of sounds if nothing is known about the words; silences are in it too."""
    scores = SCORE_WEIGHT * (log_likely - prior)
    moments, count = scores.shape
    best = scores[0].copy()
    came_from = np.zeros((moments, count), int)
    for moment in range(1, moments):
        likeliest = int(best.argmax())
        changed = best[likeliest] - CHANGE_COST
        came_from[moment] = np.where(best >= changed, np.arange(count), likeliest)
        best = np.maximum(best, changed) + scores[moment]
    path = [int(best.argmax())]
    for moment in range(moments - 1, 0, -1):
        path.append(int(came_from[moment][path[-1]]))
    path.reverse()
    sounds = []
    first = 0
    for moment in range(1, moments + 1):
        if moment == moments or path[moment] != path[first]:
            sounds.append(Sound(seconds_of(first), seconds_of(moment), all_sounds()[path[first]], NO_WORD))
            first = moment
    return sounds


def _badly_fitting(line: Line, sounds: Sequence[Sound], scores: np.ndarray) -> list[str]:
    """The words of the script that don't seem to be said, or not like that. scores: compared with the prior."""
    labels = labels_of(sounds, len(scores))
    found = []
    for number, word in enumerate(split_words(line)):
        own = [sound for sound in sounds if sound.word == number]
        if not own:
            found.append(f"{word} isn't there")
            continue
        start, end = own[0].start, own[-1].end
        moments = range(round(start / MOMENT_SECONDS), round(end / MOMENT_SECONDS))
        gap = np.mean([
            scores[moment].max() - scores[moment][labels[moment]] for moment in moments if labels[moment] != UNKNOWN
        ])
        if gap > BAD_FIT:
            found.append(f"{word} at {start:.2f}-{end:.2f} doesn't fit")
    return found


def _noises(sounds: Sequence[Sound], free: Sequence[Sound]) -> list[str]:
    """The noises, with the sounds that they are most like."""
    found = []
    for noise in sounds:
        if noise.name == NOISE:
            like = [
                sound.name for sound in free
                if sound.end > noise.start and sound.start < noise.end and sound.name != SILENCE
            ]
            found.append(f"noise at {noise.start:.2f}-{noise.end:.2f}, like {' '.join(like) or 'no sound'}")
    return found


def listen(character: Character) -> None:
    """Prints for every line what seems to differ from its script."""
    torch = need("torch")
    likely = work_files.Likely(character)
    aligned = work_files.aligned_sounds(character)
    loaded = speech_models.load(LARGE)
    tokenizer = speech_models.load_tokenizer()
    for line in read_lines(character):
        log_likely = likely.logarithm(line.id)
        free = sounds_without_script(log_likely, likely.prior)
        found = _noises(aligned[line.id], free) + _badly_fitting(line, aligned[line.id], log_likely - likely.prior)
        if line.text.strip():
            with torch.no_grad():
                found += differences(line.text, _written_down(loaded, tokenizer, line))
        if found:
            print(f"{line.id}: " + "; ".join(found), flush=True)

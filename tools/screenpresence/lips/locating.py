# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The step `locate`: where each word of the script is in the recording.

A speech model is told the words and only has to say where they are. While it "writes" each piece of a word, some parts
of its attention look at the place in the recording that it's writing about; the best way through these places from the
first piece to the last gives the times. Two models are asked, because each gets lost sometimes; `align` lets a word be
anywhere between their answers.
"""
from __future__ import annotations

from collections.abc import Sequence
from typing import Any

import numpy as np

from ..faces.acting.character import Character
from ..faces.acting.lines import Line, read_lines
from ..faces.acting.word_times import split_script
from ..json_files import read_json, write_json
from . import speech_models, work_files
from .fitting import IMPOSSIBLE, seconds_of
from .packages import need
from .sound_levels import moments_in
from .speech_models import END_TOKEN, SpeechModel

MODELS = (speech_models.MEDIUM, speech_models.LARGE)


def _attention(loaded: Any, model: SpeechModel, line: Line, tokens: Sequence[int]) -> np.ndarray:
    """How much the model looks at each moment while it writes each token: [token, moment]."""
    torch = need("torch")
    encoded = loaded.model.encoder(speech_models.mel_spectrum(line, model))
    written = [*model.start_tokens, *tokens, END_TOKEN]
    result = loaded(
        encoder_outputs=encoded, decoder_input_ids=torch.tensor([written]).cuda(), output_attentions=True
    )
    heads = torch.stack([result.cross_attentions[layer][0, head] for layer, head in model.alignment_heads])
    heads = heads.float()[:, :, :moments_in(line)]
    heads = (heads - heads.mean(1, keepdim=True)) / (heads.std(1, keepdim=True) + 1e-6)
    # the row of a token shows where the model looks to find the next one
    return heads.mean(0).cpu().numpy()[len(model.start_tokens) - 1:-1]


def first_moments(attention: np.ndarray) -> np.ndarray:
    """The moment at which each token starts, on the best way from the first token and moment to the last of both."""
    tokens, moments = attention.shape
    best = np.full((tokens + 1, moments + 1), IMPOSSIBLE)
    best[0, 0] = 0
    way = np.zeros((tokens + 1, moments + 1), int)
    for token in range(1, tokens + 1):
        for moment in range(1, moments + 1):
            ways = (best[token - 1, moment - 1], best[token - 1, moment], best[token, moment - 1])
            way[token, moment] = chosen = int(np.argmax(ways))
            best[token, moment] = ways[chosen] + attention[token - 1, moment - 1]
    first = np.zeros(tokens)
    token, moment = tokens, moments
    while token > 0 and moment > 0:
        first[token - 1] = moment - 1
        chosen = way[token, moment]
        if chosen != 2:     # it came from the token before
            token -= 1
        if chosen != 1:     # it came from the moment before
            moment -= 1
    return first


def _word_starts(loaded: Any, model: SpeechModel, tokenizer: Any, line: Line) -> list[float]:
    """When each word of the script starts, in seconds."""
    words, _ = split_script(line.text)
    if not words:
        return []
    pieces = [tokenizer.encode(" " + word, add_special_tokens=False).ids for word in words]
    first = first_moments(_attention(loaded, model, line, sum(pieces, [])))
    first_piece = np.cumsum([0] + [len(word) for word in pieces])[:-1]
    return [seconds_of(first[piece]) for piece in first_piece]


def locate(character: Character) -> None:
    """Writes located_<face>.json."""
    torch = need("torch")
    tokenizer = speech_models.load_tokenizer()
    located = {}
    for model in MODELS:
        loaded = speech_models.load(model)
        with torch.no_grad():
            located[model.name] = {
                line.id: _word_starts(loaded, model, tokenizer, line) for line in read_lines(character)
            }
        del loaded
        torch.cuda.empty_cache()
    path = work_files.located_file(character)
    write_json(path, located)
    print(f"{path}: {len(located[MODELS[0].name])} lines")


def word_ranges(character: Character) -> dict[str, np.ndarray]:
    """For each line the earliest and latest start of every word that the models gave: [word, 2]."""
    located = read_json(work_files.existing(work_files.located_file(character), f"locate {character.name}"))
    answers = [located[model.name] for model in MODELS]
    ranges = {}
    for line_id in answers[0]:
        starts = np.array([answer[line_id] for answer in answers])
        ranges[line_id] = np.stack([starts.min(0), starts.max(0)], 1)
    return ranges

# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The step `words`: when each word of a face's lines is heard, by a small speech recognition model.

The acting uses it to find the words of moods.txt until the sounds are known, and for faces whose timing is based on it
(Character.words_timed_by_sounds). Runs on the processor if there is no GPU.
"""
from __future__ import annotations

import io
from typing import Any

from ..faces.acting.character import Character
from ..faces.acting.lines import Line, read_lines
from ..json_files import write_json
from .packages import need

MODEL = "base"
BEAM_SIZE = 5


def _load_model(line: Line) -> Any:
    """The model on the GPU, or on the processor if that fails. That shows only when it's used: it's tried on a line."""
    whisper_model = need("faster_whisper").WhisperModel
    try:
        model = whisper_model(MODEL, device="cuda", compute_type="float16")
        list(model.transcribe(io.BytesIO(line.ogg), language="en")[0])
        return model
    except (RuntimeError, ValueError) as error:
        print("on the processor instead:", str(error)[:80])
        return whisper_model(MODEL, device="cpu", compute_type="int8")


def _hear_words(model: Any, line: Line, prompt: str) -> list[tuple[float, float, str]]:
    """(start, end, word) of what is heard in a line."""
    segments, _ = model.transcribe(
        io.BytesIO(line.ogg),
        language="en",
        word_timestamps=True,
        beam_size=BEAM_SIZE,
        initial_prompt=prompt,
        condition_on_previous_text=False,
    )
    words = [word for segment in segments for word in segment.words]
    return [(round(word.start, 2), round(word.end, 2), word.word.strip()) for word in words]


def transcribe(character: Character) -> None:
    """Writes the face's words.json. A face that shares the lines of another one gets only those the other hasn't."""
    shared = {line.id for line in read_lines(character.shares_script_of)} if character.shares_script_of else set()
    lines = [line for line in read_lines(character) if line.id not in shared]
    model = _load_model(lines[0])
    heard = {line.id: _hear_words(model, line, character.listening.prompt) for line in lines}
    path = character.workspace_folder / "words.json"
    write_json(path, heard)
    print(f"{path}: {len(heard)} lines, {sum(not words for words in heard.values())} without words")

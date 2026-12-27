// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The text of the open line's note, whether it is saved, and what was said about earlier takes.

import { $, element, shortTime } from "./dom.js";
import { momentLabel, selectedWords, stretchLabel, withPlace } from "./note_text.js";
import { changeNote, earlierNotes, noteOf, saveAll, savingState } from "./notes.js";
import { pause } from "./player.js";
import { on, state } from "./state.js";
import { verdictName } from "./verdicts.js";

const note = $("note");

/** Shows whether something is saved. */
export function showSaving(place, { text, isBad, updated }) {
    place.textContent = text || (updated ? `Saved ${shortTime(updated)}` : "");
    place.classList.toggle("bad", isBad);
}

/** Puts the moment, or the selected words, into the note and lets the reader write behind it. */
export function noteMoment() {
    pause();
    const { line, seconds, selection } = state;
    const label = selectedWords(line, selection) ? stretchLabel(line, selection) : momentLabel(line, seconds);
    note.value = withPlace(note.value, label);
    changeNote(line, { text: note.value });
    note.focus();
    note.setSelectionRange(note.value.length, note.value.length);
}

/** Changes the text of the note, as a wish does. */
export function setNoteText(text) {
    note.value = text;
    note.scrollTop = note.scrollHeight;
    changeNote(state.line, { text });
}

function drawEarlier() {
    const { line } = state;
    const earlier = earlierNotes(line);
    $("earlier").hidden = !earlier.length;
    $("earlier").replaceChildren(
        element("summary", { textContent: `Your notes on earlier versions (${earlier.length})` }),
        ...earlier.map(old => {
            const said = [verdictName(line, old), old.text].filter(Boolean).join("\n");
            return element("p", { textContent: `${shortTime(old.updated)}: ${said}` });
        }),
    );
}

function draw() {
    if (!state.line) return;
    const text = noteOf(state.line).text ?? "";
    if (note.value !== text) note.value = text;     // else the cursor would jump to the end
    drawEarlier();
    drawSaving();
}

function drawSaving() {
    if (state.line) showSaving($("saved"), savingState(state.line));
}

/** Connects the note. */
export function setUpNoteBox() {
    note.addEventListener("input", () => changeNote(state.line, { text: note.value }));
    note.addEventListener("blur", saveAll);
    $("moment").onclick = noteMoment;
    on("line", draw);
    on("notes", draw);
    on("saving", drawSaving);
}

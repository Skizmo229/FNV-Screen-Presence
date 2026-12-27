// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The words of the line. A click goes to a word; dragging, Shift and a click, or Shift and an arrow key select several,
// for a wish or a note about them.

import { $, element } from "./dom.js";
import { isAfterVoice, wordAt } from "./note_text.js";
import { goTo, pause } from "./player.js";
import { on, state, tell } from "./state.js";

const LONG_TEXT = 130;              // letters: more are written smaller
const LINE_HAS_STARTED_S = 0.05;

const words = $("words");
let anchor = -1;                    // the word where a selection started
let isDragged = false;

const spans = () => [...words.children];

/** Selects the words from one to another, in any order; null selects nothing. */
export function selectWords(from, to) {
    state.selection = from === null || from === to ? null : [Math.min(from, to), Math.max(from, to)];
    const [first, last] = state.selection ?? [0, -1];
    spans().forEach((span, place) => span.classList.toggle("selected", place >= first && place <= last));
    tell("selection");
}

/** Makes the selection a word longer or shorter at the end that isn't its start. */
export function stretchSelection(by) {
    if (!state.selection) anchor = Math.max(0, wordAt(state.line, state.seconds));
    const [first, last] = state.selection ?? [anchor, anchor];
    const end = anchor === first ? last : first;
    const moved = Math.max(0, Math.min(state.line.words.length - 1, end + by));
    pause();
    selectWords(anchor, moved);
    goTo(state.line.words[Math.min(anchor, moved)][0]);
}

/** Whether a word is said while the two versions of the line differ. */
function isChanged(place) {
    const { words: said, pair, voice_ends_s: end } = state.line;
    const from = said[place][0];
    const to = said[place + 1]?.[0] ?? end;
    return pair?.changes.some(change => change[0] < to && change[1] > from) ?? false;
}

function draw() {
    const { line } = state;
    words.classList.toggle("long", line.text.length > LONG_TEXT);
    words.replaceChildren(...line.words.flatMap(([, word], place) => [
        element("span", { textContent: word, className: isChanged(place) ? "changed" : "" }), " ",
    ]));
    anchor = -1;
    isDragged = false;
    selectWords(null);
}

function showMoment() {
    const { line, seconds } = state;
    const isSaid = seconds > LINE_HAS_STARTED_S && !isAfterVoice(line, seconds);
    const now = isSaid ? wordAt(line, seconds) : -1;
    spans().forEach((span, place) => span.classList.toggle("now", place === now));
}

/** The place of the word under the pointer; -1 if there is none. */
function wordUnder(event) {
    const span = document.elementFromPoint(event.clientX, event.clientY)?.closest("#words span");
    return spans().indexOf(span);
}

function pointerDown(event) {
    if (event.button) return;
    const word = wordUnder(event);
    if (word < 0) return selectWords(null);
    if (event.shiftKey && anchor >= 0) {
        selectWords(anchor, word);
    } else {
        selectWords(null);
        anchor = word;
    }
    isDragged = true;
    words.setPointerCapture(event.pointerId);
}

/** Connects the words. */
export function setUpWords() {
    words.addEventListener("pointerdown", pointerDown);
    words.addEventListener("pointermove", event => {
        const word = isDragged && !event.shiftKey ? wordUnder(event) : -1;
        if (word >= 0) selectWords(anchor, word);
    });
    words.addEventListener("pointerup", () => {
        if (!isDragged) return;
        isDragged = false;
        goTo(state.line.words[state.selection?.[0] ?? anchor][0]);
    });
    words.addEventListener("pointercancel", () => {     // the finger scrolls
        isDragged = false;
        selectWords(null);
    });
    on("line", draw);
    on("time", showMoment);
}

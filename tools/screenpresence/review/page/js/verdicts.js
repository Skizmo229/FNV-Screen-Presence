// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The verdicts: what they are called, and the buttons for the open line.
//
// Saved are "good", "minor" and "fix". For a line in two versions the reader says which one is right: that is "good" as
// well, and the note says of which version.

import { $, element } from "./dom.js";
import { changeNote, noteOf, verdictOf } from "./notes.js";
import { on, state } from "./state.js";

const VERDICTS = [["good", "Right"], ["minor", "A small flaw"], ["fix", "Needs a fix"]];

/** What a verdict on a line is called. */
export function verdictName(line, { choice, version }) {
    if (line.pair && choice === "good" && version) return `\u201c${line.pair[version]}\u201d is right`;
    return VERDICTS.find(([name]) => name === choice)?.[1] ?? "";
}

/** The buttons for a line: [verdict, version, title]. */
function choicesFor({ pair }) {
    if (!pair) return VERDICTS.map(([choice, title]) => [choice, "", title]);
    return [
        ["good", "first", `\u201c${pair.first}\u201d is right`],
        ["good", "second", `\u201c${pair.second}\u201d is right`],
        ["fix", "", "Neither is right"],
    ];
}

/** Gives the open line the verdict of a button, counted from 0. The same one again takes it back. */
export function judge(place) {
    const [choice, version] = choicesFor(state.line)[place];
    const now = noteOf(state.line);
    const isSame = now.choice === choice && (now.version ?? "") === version;
    changeNote(state.line, isSame ? { choice: null, version: "" } : { choice, version });
}

/** Says that the open line is right as it is, if it has no verdict yet. */
export function judgeRight() {
    if (!verdictOf(state.line)) changeNote(state.line, { choice: "good", version: state.line.pair?.current ?? "" });
}

function draw() {
    $("verdicts").replaceChildren(...choicesFor(state.line).map(([choice, version, title], place) => {
        const button = element("button", { type: "button", className: choice, onclick: () => judge(place) }, title,
            element("kbd", { textContent: place + 1 }));
        button.setAttribute("role", "radio");
        button.dataset.version = version;
        return button;
    }));
    markChosen();
}

function markChosen() {
    if (!state.line) return;
    const verdict = verdictOf(state.line);
    const version = noteOf(state.line).version ?? "";
    for (const button of $("verdicts").children) {
        const isChosen = button.className === verdict && button.dataset.version === version;
        button.setAttribute("aria-checked", isChosen);
    }
}

/** Connects the buttons. */
export function setUpVerdicts() {
    on("line", draw);
    on("notes", markChosen);
}

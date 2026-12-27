// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What the page shows at the moment, and how its parts hear of a change.
//
// A part that changes something calls tell(), and all that show it listen with on():
//
//     line        another line was opened
//     time        the film is at another moment
//     selection   other words are selected
//     notes       a verdict or a note has changed, here or where they are saved
//     saving      a note is being saved, was saved, or couldn't be

export const state = {
    page: null,         // page.json
    lines: [],          // lines.json
    line: null,         // the one that is open
    tab: "",
    filter: "all",
    query: "",
    seconds: 0,         // where the film is
    selection: null,    // [first, last] of the selected words
};

const listeners = {};

/** Calls the function whenever this happens. */
export function on(event, listener) {
    (listeners[event] ??= []).push(listener);
}

/** Says that something has happened. */
export function tell(event) {
    for (const listener of listeners[event] ?? []) listener();
}

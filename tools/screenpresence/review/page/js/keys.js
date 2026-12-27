// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The keys. They work everywhere but while somebody writes; Escape ends that.

import { $ } from "./dom.js";
import { noteMoment } from "./note_box.js";
import { nextChange, toggleLoop, toggleMouth } from "./pair_view.js";
import { changeSpeed, playAgain, step, toggleGoing, togglePlaying } from "./player.js";
import { state } from "./state.js";
import { judge, judgeRight } from "./verdicts.js";
import { selectWords, stretchSelection } from "./words.js";

const FIELDS = ["TEXTAREA", "INPUT"];
const BUTTONS = ["BUTTON", "SUMMARY"];

/** Connects the keys. openNext(by): opens the line so many places further; toggleLarge: a larger film. */
export function setUpKeys(openNext, toggleLarge) {
    const actions = {
        " ": togglePlaying,
        arrowleft: () => step(-1),
        arrowright: () => step(1),
        arrowdown: () => openNext(1),
        arrowup: () => openNext(-1),
        j: () => openNext(1),
        k: () => openNext(-1),
        1: () => judge(0),
        2: () => judge(1),
        3: () => judge(2),
        enter: () => {
            judgeRight();
            openNext(1);
        },
        m: noteMoment,
        n: () => $("note").focus(),
        r: playAgain,
        s: changeSpeed,
        g: toggleGoing,
        l: toggleLarge,
        o: () => { if (state.line.pair) toggleLoop(); },
        c: nextChange,
        z: () => { if (state.line.pair) toggleMouth(); },
        escape: () => selectWords(null),
    };

    addEventListener("keydown", event => {
        const { target } = event;
        if (event.ctrlKey || event.metaKey || event.altKey || !state.line) return;
        if (FIELDS.includes(target.tagName)) {
            if (event.key === "Escape") target.blur();
            return;
        }
        if (event.shiftKey && ["ArrowLeft", "ArrowRight"].includes(event.key)) {
            event.preventDefault();
            stretchSelection(event.key === "ArrowLeft" ? -1 : 1);
            return;
        }
        const key = event.key.toLowerCase();
        const isButton = BUTTONS.includes(target.tagName);
        // Enter presses a button that was reached with Tab; but not one that was just used to judge or to play
        const isButtonsOwn = key === "enter" && isButton && !target.closest(".list, .verdicts, .buttons, .go");
        if (!(key in actions) || isButtonsOwn) return;
        event.preventDefault();
        if (isButton) target.blur();
        actions[key]();
    });
}

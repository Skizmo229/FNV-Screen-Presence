// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What can be asked for at a place: the moods, for a drawn face as a grid of small faces, and for Mr. House also what
// can be wrong. A click writes it into the note.

import { $, element } from "./dom.js";
import { currentMood } from "./lane.js";
import { placeOf, wishesAt, withWish } from "./note_text.js";
import { noteOf } from "./notes.js";
import { setNoteText } from "./note_box.js";
import { pause } from "./player.js";
import { on, state } from "./state.js";

let drawn = "";                     // what the buttons show: "time" comes with every picture

function headingFor({ name, isMoment }) {
    const asksForChange = state.page.flaws.length > 0;
    if (name === null) {
        const heading = asksForChange ? "What should change in the whole line" : "Pick a mood for the whole line";
        return [heading, state.selection ? "" : ", or select words first"];
    }
    if (isMoment) return [`${asksForChange ? "What should change at" : "Pick a mood at"} ${name}`, ""];
    return [`${asksForChange ? "What should change in" : "Pick a mood for"} ${name}`, ""];
}

function pick(wish) {
    if (!state.selection) pause();
    const { moods, flaws } = state.page;
    const { label } = placeOf(state.line, state.seconds, state.selection);
    setNoteText(withWish(noteOf(state.line).text ?? "", label, wish, moods, flaws));
}

function draw() {
    if (!state.line) return;
    const place = placeOf(state.line, state.seconds, state.selection);
    const known = [...state.page.moods, ...state.page.flaws];
    const picked = wishesAt(noteOf(state.line).text ?? "", place.label, known).map(({ wish }) => wish);
    const now = currentMood();
    const wanted = JSON.stringify([place, !!state.selection, picked, now]);
    if (wanted === drawn) return;
    drawn = wanted;
    const [heading, hint] = headingFor(place);
    $("wish-place").replaceChildren(heading, element("span", { textContent: hint }));
    for (const button of $("wishes").querySelectorAll("button")) {
        button.setAttribute("aria-pressed", picked.includes(button.value));
        button.classList.toggle("now", button.value === now);
    }
}

/** A button for a mood or a flaw. */
function wishButton(wish, ...content) {
    const onclick = event => {
        if (event.detail) event.currentTarget.blur();       // clicked, not pressed by a key: the keys stay the player's
        pick(wish);
    };
    return element("button", { type: "button", value: wish, onclick }, ...content, wish);
}

/** The small face of a mood, cut out of the picture with all of them. */
function faceOf(place, count) {
    const face = element("i");
    face.style.backgroundPosition = `${100 * place / Math.max(1, count - 1)}% 0`;
    return face;
}

/** Makes the buttons, once page.json is there. */
export function setUpWishes() {
    const { moods, flaws, mood_picture: picture } = state.page;
    $("flaws").append(...flaws.map(flaw => wishButton(flaw)));
    $("moods").append(...moods.map((mood, place) => wishButton(mood, picture ? faceOf(place, moods.length) : null)));
    if (picture) {
        $("moods").classList.add("faces");
        // A whole address: a style sheet would look for the picture in its own folder
        $("moods").style.setProperty("--mood-faces", `url("${new URL(picture, document.baseURI)}")`);
    }
    for (const event of ["line", "time", "selection", "notes"]) on(event, draw);
}

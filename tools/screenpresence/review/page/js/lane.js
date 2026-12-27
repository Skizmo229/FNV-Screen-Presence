// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The lane under the film: its moods and gestures, or what was asked for; where two versions differ; and where it is.
// A click or a drag goes to a moment.

import { $, element } from "./dom.js";
import { goTo } from "./player.js";
import { on, state } from "./state.js";
import { selectWords } from "./words.js";

// Gestures are short, so they are written below the moods
const GESTURES = { nod: "nods", wink: "winks", left: "looks left", right: "looks right", up: "looks up" };
const SOON_S = 0.1;                 // a mood counts as reached a little before it

const lane = $("lane");
let head = null;

const isGesture = ([, name]) => name in GESTURES && !state.page.moods.includes(name);
const share = seconds => `${100 * seconds / state.line.seconds}%`;

/** A part of the lane from one moment to another. */
function part(className, from, to, text = "") {
    const made = element("div", { className, textContent: text, title: text });
    made.style.left = share(from);
    made.style.width = share(to - from);
    made.dataset.from = from;
    made.dataset.to = to;
    return made;
}

function draw() {
    const { line } = state;
    const moods = line.lane.filter(mark => !isGesture(mark));
    const parts = moods.map(([seconds, name], index) => {
        const from = index ? seconds : 0;
        return part("mood", from, moods[index + 1]?.[0] ?? line.seconds, name);
    });
    for (const [seconds, name] of line.lane.filter(isGesture)) {
        parts.push(part("gesture", seconds, line.seconds, GESTURES[name]));
    }
    for (const [from, to] of line.pair?.changes ?? []) parts.push(part("change", from, to));
    head = element("div", { className: "head" });
    lane.replaceChildren(...parts, head);
    lane.title = state.page.lane_hint;
}

function showMoment() {
    if (!head) return;
    head.style.left = share(state.seconds);
    const moods = [...lane.querySelectorAll(".mood")];
    const now = moods.findLast(mood => Number(mood.dataset.from) <= state.seconds + SOON_S);
    for (const mood of moods) mood.classList.toggle("now", mood === now);
    for (const change of lane.querySelectorAll(".change")) {
        const { from, to } = change.dataset;
        change.classList.toggle("now", state.seconds >= Number(from) && state.seconds < Number(to));
    }
}

/** The mood that the lane shows now. */
export function currentMood() {
    return lane.querySelector(".mood.now")?.title ?? "";
}

function goToPointer(event) {
    const box = lane.getBoundingClientRect();
    selectWords(null);
    goTo((event.clientX - box.left) / box.width * state.line.seconds);
}

/** Connects the lane. */
export function setUpLane() {
    let isDragged = false;
    lane.addEventListener("pointerdown", event => {
        isDragged = true;
        lane.setPointerCapture(event.pointerId);
        goToPointer(event);
    });
    lane.addEventListener("pointermove", event => { if (isDragged) goToPointer(event); });
    for (const event of ["pointerup", "pointercancel"]) lane.addEventListener(event, () => { isDragged = false; });
    on("line", draw);
    on("time", showMoment);
}

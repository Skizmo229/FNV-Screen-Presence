// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Shows a line in two versions. The film has both side by side, so they always run together; each half is painted on a
// canvas of its own, which can also show only the mouth.

import { $, press } from "./dom.js";
import { playFrom } from "./player.js";
import { on, state } from "./state.js";

const MOST_PIXELS = 900;            // of a canvas: the film has no more to show
const WITHOUT_LAYOUT = 500;         // before the page knows how large it is

const video = $("video");
const canvases = [$("first"), $("second")];
let isLooping = true;
let isClose = false;
let place = 0;                      // which of the changes is looped

/** [from, to] of what is played over and over; null if the whole film is. */
export function pairLoop() {
    return state.line?.pair && isLooping ? state.line.pair.loops[place] ?? null : null;
}

/** Plays the whole film from now on. */
export function stopPairLoop() {
    isLooping = false;
    press("loop", false);
}

export function toggleLoop() {
    isLooping = !isLooping;
    press("loop", isLooping);
    if (pairLoop()) playFrom(pairLoop()[0]);
}

/** Goes to the next place where the versions differ. */
export function nextChange() {
    const loops = state.line.pair?.loops;
    if (!loops?.length) return;
    place = (place + 1) % loops.length;
    isLooping = true;
    press("loop", true);
    nameChange();
    playFrom(loops[place][0]);
}

export function toggleMouth() {
    isClose = !isClose;
    press("mouth", isClose);
    paint();
}

function nameChange() {
    const count = state.line.pair.loops.length;
    $("change").hidden = count < 2;
    $("change").firstElementChild.textContent = `Change ${place + 1} of ${count}`;
}

/** Paints both halves of the picture that the video shows now. */
function paint() {
    const size = video.videoHeight;
    if (!state.line?.pair || !size || video.readyState < HTMLMediaElement.HAVE_CURRENT_DATA) return;
    const [left, top, part] = isClose ? state.line.pair.mouth : [0, 0, 1];
    canvases.forEach((canvas, half) => {
        const pen = canvas.getContext("2d");
        pen.imageSmoothingQuality = "high";
        const from = [(half + left) * size, top * size, part * size, part * size];
        pen.drawImage(video, ...from, 0, 0, canvas.width, canvas.height);
    });
}

/** Makes the canvases as sharp as the screen. */
function fitCanvases() {
    for (const canvas of canvases) {
        const pixels = Math.round(Math.min(MOST_PIXELS, canvas.clientWidth * devicePixelRatio)) || WITHOUT_LAYOUT;
        if (canvas.width !== pixels) canvas.width = canvas.height = pixels;
    }
    paint();
}

/** Changes the page for a line with two versions, or back. */
function showLine() {
    const { pair } = state.line;
    $("one").classList.toggle("pair", !!pair);
    place = 0;
    if (!pair) return;
    isLooping = true;
    press("loop", true);
    for (const name of ["first", "second"]) {
        $(`${name}-name`).textContent = pair[name];
        $(name).parentElement.classList.toggle("current", pair.current === name);
    }
    nameChange();
}

/** Connects the buttons and the canvases. It comes before the player: the player asks for the loop. */
export function setUpPairView() {
    on("line", showLine);
    on("time", paint);
    new ResizeObserver(fitCanvases).observe($("first"));
    if (video.requestVideoFrameCallback) {
        const paintEach = () => {
            paint();
            video.requestVideoFrameCallback(paintEach);
        };
        video.requestVideoFrameCallback(paintEach);
    }
    $("loop").onclick = toggleLoop;
    $("change").onclick = nextChange;
    $("mouth").onclick = toggleMouth;
}

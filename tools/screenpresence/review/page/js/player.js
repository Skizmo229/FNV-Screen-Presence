// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Plays the film of the open line.
//
// Where he waits for an answer, the wait repeats by itself, as in the game, until the reader does something. A line in
// two versions plays only the part that changed, over and over; pair_view.js shows its two halves.

import { $, press } from "./dom.js";
import { filmAddress, loadAhead } from "./films.js";
import { lineFurther } from "./filters.js";
import { pairLoop, stopPairLoop } from "./pair_view.js";
import { on, state, tell } from "./state.js";

const SPEEDS = [[1, "Full speed"], [0.5, "Half speed"], [0.25, "Quarter speed"]];
const INTO_PICTURE_S = 0.005;       // so far behind the start of a picture, the video shows that one and not the last
const END_S = 0.025;                // a wait goes back to its start so long before the film ends, without a gap
const AT_START_S = 0.05;

const video = $("video");
let speed = 0;
let isGoing = false;                // on to the next line by itself
let wantsToPlay = false;            // as soon as the film is there
let startAt = 0;
let hasPlayedHere = false;          // it came to this place by playing, not by stepping or dragging
let nextTick = 0;

/** Loads the film of the open line. play: starts it too. */
export function loadFilm(play) {
    const line = state.line;
    wantsToPlay = play;
    startAt = pairLoop()?.[0] ?? 0;
    video.pause();
    video.removeAttribute("src");
    $("start").hidden = play;
    filmAddress(line.video).then(address => {
        if (state.line !== line) return;
        video.src = address;
        video.currentTime = startAt;
        if (wantsToPlay) start();
    }, () => {
        if (state.line === line) $("time").textContent = "The film did not load. Press Play to try again.";
    });
    const next = lineFurther(1);
    if (next) loadAhead(next.video);
}

function start() {
    hasPlayedHere = true;
    video.playbackRate = SPEEDS[speed][0];
    video.play()?.catch(() => {});      // the browser may want a click first
}

/** Plays, or stops. */
export function togglePlaying() {
    if (!video.src) return loadFilm(true);
    if (!video.paused) return video.pause();
    const loop = pairLoop();
    const isInLoop = loop && video.currentTime >= loop[0] - INTO_PICTURE_S && video.currentTime < loop[1];
    if (loop && !isInLoop) video.currentTime = loop[0];
    else if (video.ended) video.currentTime = 0;
    start();
}

/** Stops the film. Afterwards state.seconds is exactly where it stands, also if no picture was drawn meanwhile. */
export function pause() {
    video.pause();
    showMoment();
}

/** Plays the line from its start. */
export function playAgain() {
    if (!video.src) return loadFilm(true);
    stopPairLoop();
    video.currentTime = 0;
    start();
}

/** Plays from a moment on. */
export function playFrom(seconds) {
    video.currentTime = seconds;
    start();
}

/** Goes to a moment. */
export function goTo(seconds) {
    hasPlayedHere = !video.paused;
    video.currentTime = Math.max(0, Math.min(state.line.seconds - 2 * INTO_PICTURE_S, seconds + INTO_PICTURE_S));
    showMoment();
}

/** Goes so many pictures on, or back. */
export function step(pictures) {
    video.pause();
    stopPairLoop();
    const length = state.page.step_s;
    goTo((Math.floor(video.currentTime / length + 0.01) + pictures) * length);
}

/** Full speed, half, a quarter. */
export function changeSpeed() {
    speed = (speed + 1) % SPEEDS.length;
    $("speed").firstElementChild.textContent = SPEEDS[speed][1];
    press("speed", speed > 0);
    video.playbackRate = SPEEDS[speed][0];
}

/** Whether the next line starts when this one ends. */
export function toggleGoing() {
    isGoing = !isGoing;
    press("going", isGoing);
    if (isGoing && video.paused) togglePlaying();
}

/** Whether he waits here for as long as the reader does nothing. */
function repeatsWait() {
    return state.line?.waits_from_s != null && !(isGoing && document.activeElement !== $("note"));
}

function repeatWait() {
    video.currentTime = state.line.waits_from_s + INTO_PICTURE_S;
}

/** Tells everybody where the film is, and again with every picture while it plays. */
function showMoment() {
    if (!state.line) return;
    const loop = pairLoop();
    if (!video.paused && !video.seeking) {
        if (loop && video.currentTime >= loop[1]) video.currentTime = loop[0];
        else if (!loop && repeatsWait() && video.currentTime >= state.line.seconds - END_S) repeatWait();
    }
    state.seconds = video.src ? video.currentTime : startAt;
    if (video.src) $("time").textContent = `${state.seconds.toFixed(2)} of ${state.line.seconds.toFixed(1)} s`;
    tell("time");
    cancelAnimationFrame(nextTick);
    if (!video.paused) nextTick = requestAnimationFrame(showMoment);
}

/** What happens at the end of a film: the wait or the change again, or the next line. goOn: opens and plays a line. */
function atEnd(goOn) {
    if (!hasPlayedHere) return;
    if (pairLoop()) return playFrom(pairLoop()[0]);
    if (repeatsWait()) {
        repeatWait();
        return start();
    }
    if (!isGoing || document.activeElement === $("note")) return;
    const next = lineFurther(1);
    if (next) goOn(next);
    else toggleGoing();
}

/** Connects the video and its buttons. goOn: opens a line and plays it. */
export function setUpPlayer(goOn) {
    for (const event of ["play", "pause", "ended", "seeked", "loadeddata"]) {
        video.addEventListener(event, () => {
            if (event === "play") wantsToPlay = false;
            $("play").firstElementChild.textContent = video.paused ? "Play" : "Pause";
            $("start").hidden = !video.paused || wantsToPlay || video.currentTime > startAt + AT_START_S;
            showMoment();
        });
    }
    // Where the browser draws nothing for a while, no picture tells when a loop has to begin again
    video.addEventListener("timeupdate", showMoment);
    video.addEventListener("ended", () => atEnd(goOn));
    $("stage").onclick = togglePlaying;
    $("play").onclick = togglePlaying;
    $("again").onclick = playAgain;
    $("back").onclick = () => step(-1);
    $("on").onclick = () => step(1);
    $("speed").onclick = changeSpeed;
    $("going").onclick = toggleGoing;
    on("line", () => { $("again").hidden = state.line.waits_from_s == null; });
}

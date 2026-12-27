// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The start of the page: loads what it shows, connects its parts, and opens the line where the reader stopped.

import { $, press } from "./dom.js";
import { lineFurther } from "./filters.js";
import { setUpGeneral } from "./general.js";
import { setUpKeys } from "./keys.js";
import { setUpLane } from "./lane.js";
import { newsName, setUpList } from "./list.js";
import { setUpNoteBox } from "./note_box.js";
import { restoreDrafts, saveAll, useStore, verdictOf } from "./notes.js";
import { setUpPairView } from "./pair_view.js";
import { loadFilm, setUpPlayer } from "./player.js";
import { on, state, tell } from "./state.js";
import { openStore, stateBeforeReload } from "./store.js";
import { setUpVerdicts } from "./verdicts.js";
import { setUpWishes } from "./wishes.js";
import { setUpWords } from "./words.js";

const placeName = () => `review-${state.page.who}-line`;

/** Opens a line. play: starts its film too. */
function openLine(line, play = false) {
    if (!line) return;
    saveAll();
    state.line = line;
    if (!state.query.trim()) state.tab = line.tab;
    state.seconds = 0;
    tell("line");
    loadFilm(play);
    rememberPlace(line);
}

/** Opens the line so many places further in the list. */
function openNext(by) {
    openLine(lineFurther(by), true);
}

/** So that the page opens here the next time, and so that its address leads to this line. */
function rememberPlace(line) {
    try {
        history.replaceState(null, "", `#line-${line.number}`);
        localStorage.setItem(placeName(), line.id);
    } catch { /* not every browser allows it */ }
}

function lineInAddress() {
    const number = /^#line-(\d+)$/.exec(location.hash)?.[1];
    return state.lines.find(line => line.number === Number(number));
}

/** The line to begin with: the one in the address, where the reader stopped, the first new one, the first one. */
function firstLine() {
    let last = null;
    try { last = localStorage.getItem(placeName()); } catch { /* it isn't known */ }
    return lineInAddress()
        ?? state.lines.find(line => line.id === last)
        ?? state.lines.find(line => line.news === "new" && !verdictOf(line))
        ?? state.lines[0];
}

/** What is said about the open line besides its words and its film. */
function showAbout() {
    const { line } = state;
    $("number").textContent = line.number;
    $("news").textContent = newsName(line);
    $("news").className = `news ${line.news ?? ""}`;
    $("cue").textContent = line.cue ?? "";
    $("answer").hidden = !line.answer;
    $("answer").textContent = line.answer ? `Answer: ${line.answer}` : "";
    $("remarks").hidden = !line.pair;
    $("remarks").replaceChildren(...(line.pair?.remarks ?? []).map(remark => {
        const row = document.createElement("li");
        row.textContent = remark;
        return row;
    }));
    showRemake();
}

/** For Mr. House: what the verdict means for the game and for the credits. */
function showRemake() {
    const { line } = state;
    if (!line?.remake) return;
    const { credits, lines } = line.remake;
    const verdict = verdictOf(line);
    let says = line.in_game ? "This take is in the game." : "Not in the game yet: it waits for your verdict.";
    if (verdict === "fix") {
        says = `Making it again takes about ${credits} credits`;
        says += lines > 1 ? `: this speech has ${lines} lines, made in one go.` : ".";
    } else if (verdict && !line.in_game) {
        says = "It goes into the game with the next update.";
    }
    $("remake").hidden = false;
    $("remake").textContent = says;
}

function toggleLarge() {
    press("large", $("one").classList.toggle("large"));
}

/** Connects all parts. Those that show the line come before the player, which tells them where the film is. */
function setUp() {
    const isWide = state.page.picture_ratio !== "1";
    $("one").classList.toggle("wide-picture", isWide);
    $("one").style.setProperty("--picture-ratio", state.page.picture_ratio);
    on("line", showAbout);
    on("notes", showRemake);
    setUpPairView();
    setUpWords();
    setUpLane();
    setUpVerdicts();
    setUpNoteBox();
    setUpWishes();
    setUpList(openLine);
    setUpGeneral();
    setUpPlayer(line => openLine(line, true));
    setUpKeys(openNext, toggleLarge);
    $("previous").onclick = () => openNext(-1);
    $("next").onclick = () => openNext(1);
    $("large").onclick = toggleLarge;
    addEventListener("hashchange", () => {
        const line = lineInAddress();
        if (line && line !== state.line) openLine(line);
    });
    addEventListener("pagehide", saveAll);
}

async function load(name) {
    const response = await fetch(name);
    if (!response.ok) throw new Error(`${name}: ${response.status}`);
    return response.json();
}

async function start() {
    try {
        [state.page, state.lines] = await Promise.all([load("page.json"), load("lines.json")]);
    } catch (error) {
        $("loading").textContent = `The lines did not load. Reload the page to try again. (${error.message})`;
        return;
    }
    restoreDrafts(await stateBeforeReload());
    setUp();
    $("loading").hidden = true;
    $("main").hidden = false;
    openLine(firstLine());
    useStore(await openStore());
}

start();

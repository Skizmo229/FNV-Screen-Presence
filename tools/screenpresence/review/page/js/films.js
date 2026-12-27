// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Loads the films. Several lie behind each other in one file, and lines.json says which bytes are a line's:
// "media/h12-1a2b3c4d.mp4#from-to". Files are loaded whole, so that going to a moment is exact and the next line starts
// at once.

const MOST_FILES = 8;               // in memory; each has a few megabytes
const MOST_FILMS = 12;

const files = new Map();            // {file: promise of its content}
const films = new Map();            // {film: promise of an address for the video element}

/** The address of a film for the video element. A film that couldn't be loaded is tried again the next time. */
export function filmAddress(video) {
    return remembered(films, video, MOST_FILMS, loadFilm, address => URL.revokeObjectURL(address));
}

/** Loads a film that will probably be wanted next. */
export function loadAhead(video) {
    filmAddress(video).catch(() => {});
}

/** What was loaded before, or is loaded now. The one that wasn't used for the longest time makes room. */
function remembered(cache, name, most, load, forget = () => {}) {
    const found = cache.get(name) ?? load(name);
    cache.delete(name);
    cache.set(name, found);
    found.catch(() => cache.delete(name));
    if (cache.size > most) {
        const [oldest, content] = cache.entries().next().value;
        cache.delete(oldest);
        content.then(forget, () => {});
    }
    return found;
}

async function loadFilm(video) {
    const [file, bytes] = video.split("#");
    const [from, to] = bytes.split("-").map(Number);
    const content = await remembered(files, file, MOST_FILES, loadFile);
    return URL.createObjectURL(content.slice(from, to, "video/mp4"));
}

async function loadFile(file) {
    const response = await fetch(file);
    if (!response.ok) throw new Error(`${file}: ${response.status}`);
    return response.blob();
}

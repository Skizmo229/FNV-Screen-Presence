-- SPDX-License-Identifier: GPL-3.0-or-later
-- Copyright (C) 2026 Screen Presence contributors
--
-- Lets recorder.py start and stop the recording of the OBS in which this script runs. No network and no key presses:
-- recorder.py writes "<number> start" or "<number> stop" into order.txt, and this script writes what it is doing into
-- answer.txt: "<number> ready", "<number> recording" or "<number> stopped <file>". Both files are beside this script,
-- of which recorder.py puts a copy into the workspace.
obs = obslua

local FOLDER = script_path()
local LOOK_EVERY_MS = 30
local LOOKS_BEFORE_REPEATING = 10

local order_number = 0          -- of the order it is carrying out
local looks_until_repeat = 0
local undelivered = nil         -- an answer that could not be written yet

-- Writes the answer in one go. The old one may just be read: then this is tried again at the next look.
local function deliver()
    local file = io.open(FOLDER .. "answer.tmp", "w")
    if not file then return end
    file:write(undelivered .. "\n")
    file:close()
    os.remove(FOLDER .. "answer.txt")
    if os.rename(FOLDER .. "answer.tmp", FOLDER .. "answer.txt") then undelivered = nil end
end

local function answer(text)
    undelivered = text
    deliver()
end

-- The number and the word of the order that is there, or nothing.
local function read_order()
    local file = io.open(FOLDER .. "order.txt", "r")
    if not file then return nil end
    local number, word = (file:read("*l") or ""):match("^(%d+) (%a+)$")
    file:close()
    return tonumber(number), word
end

local function look()
    if undelivered then deliver() end
    local number, word = read_order()
    if not number then return end
    if number ~= order_number then
        order_number = number
        looks_until_repeat = 0
    end
    -- OBS ignores an order while it is still ending the recording before: so it is repeated until it is carried out.
    local is_recording = obs.obs_frontend_recording_active()
    looks_until_repeat = looks_until_repeat - 1
    if looks_until_repeat > 0 or is_recording == (word == "start") then return end
    looks_until_repeat = LOOKS_BEFORE_REPEATING
    if is_recording then
        obs.obs_frontend_recording_stop()
    else
        obs.obs_frontend_recording_start()
    end
end

local function on_event(event)
    if event == obs.OBS_FRONTEND_EVENT_RECORDING_STARTED then
        answer(order_number .. " recording")
    elseif event == obs.OBS_FRONTEND_EVENT_RECORDING_STOPPED then
        answer(order_number .. " stopped " .. (obs.obs_frontend_get_last_recording() or ""))
    elseif event == obs.OBS_FRONTEND_EVENT_FINISHED_LOADING then
        answer("0 ready")
    end
end

function script_description()
    return "Screen Presence: records the game while it is filmed"
end

function script_load()
    obs.timer_add(look, LOOK_EVERY_MS)
    obs.obs_frontend_add_event_callback(on_event)
end

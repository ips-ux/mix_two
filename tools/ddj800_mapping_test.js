// AI-generated (Claude Code, 2026-10-28). Start of AI-generated text.
// Mock-engine checks for the DDJ-800 mapping script: Beat Loop pads,
// hot cues A-P on two pages, PAGE in hot cue mode, SHIFT + BROWSE zoom,
// key shift and keyboard modes, SHIFT + RELOOP/EXIT, SLIP REVERSE's 8-beat
// limit, Super Fast Search, and that every bound handler runs without an
// error.
// Run from the repository root: node tools/ddj800_mapping_test.js
// End of AI-generated text.
"use strict";
const fs = require("fs");
const vm = require("vm");

const values = {};
const sets = [];
const leds = [];
const conns = {};
const handlers = {};
const key = (g, k) => g + "," + k;
const params = {};
const ranges = {};

const engine = {
    getValue: (g, k) => (key(g, k) in values ? values[key(g, k)] : (k === "num_samplers" ? 16 : 0)),
    setValue: (g, k, v) => {
        // A control with a range keeps its value inside it, as the real
        // control does (ControlPotmeterBehavior::setFilter, which the
        // stepped integer behaviour of the Beat FX beat parameter uses).
        const range = ranges[key(g, k)];
        if (range) {
            v = Math.min(range.max, Math.max(range.min, v));
        }
        values[key(g, k)] = v;
        sets.push([g, k, v]);
        (conns[key(g, k)] || []).forEach(cb => cb(v, g, k));
    },
    // reset() sets the control to its default value, as ControlProxy::reset().
    reset: (g, k) => {
        const range = ranges[key(g, k)];
        engine.setValue(g, k, range ? range.def : 0);
    },
    getParameter: (g, k) => params[key(g, k)] || 0,
    setParameter: (g, k, v) => { params[key(g, k)] = v; sets.push([g, k, v]); },
    getSetting: () => undefined,
    makeConnection: (g, k, cb) => {
        (conns[key(g, k)] = conns[key(g, k)] || []).push(cb);
        return {trigger: () => cb(engine.getValue(g, k), g, k), disconnect: () => {}};
    },
    softTakeover: () => {},
    scratchEnable: () => {}, scratchDisable: () => {}, scratchTick: () => {},
    isScratching: () => false,
    beginTimer: (ms, cb, oneShot) => { timers[++timerId] = {ms, cb, oneShot}; return timerId; },
    stopTimer: id => { delete timers[id]; },
};
const timers = {};
let timerId = 0;
const midi = {
    sendShortMsg: (s, n, v) => leds.push([s, n, v]),
    sendSysexMsg: () => {},
    makeInputHandler: (s, n, cb) => {
        (handlers[s * 0x80 + n] = handlers[s * 0x80 + n] || []).push(cb);
        return {disconnect: () => {}};
    },
};
const ctx = vm.createContext({engine, midi, console, print: console.log, script: {}});
const scriptPath = process.argv[2] || "res/controllers/Pioneer-DDJ-800-script.js";
vm.runInContext(fs.readFileSync(scriptPath, "utf8") + "\nthis.PioneerDDJ800 = PioneerDDJ800;", ctx);
const P = ctx.PioneerDDJ800;
values["[App],num_decks"] = 4;
P.init("DDJ-800", false);
const initialAlt = [engine.getValue("[Skin]", "left_deck_alt"), engine.getValue("[Skin]", "right_deck_alt")];

function send(status, midino, value) {
    (handlers[status * 0x80 + midino] || []).forEach(cb => cb(status & 0x0F, midino, value, status));
}
let failures = 0;
function check(name, ok) {
    console.log((ok ? "PASS " : "FAIL ") + name);
    if (!ok) failures++;
}
const cc14 = (status, midino, v) => {
    const raw = Math.round(v * 0x3FFF);
    send(status, midino, raw >> 7);
    send(status, midino + 0x20, raw & 0x7F);
};
const near = (a, b) => Math.abs(a - b) < 0.001;
const setsSince = n => sets.slice(n);
const did = (from, g, k, v) => setsSince(from).some(s => s[0] === g && s[1] === k && (v === undefined || s[2] === v));

// AI-generated (Claude Code). Start of AI-generated text.
// Mixer strip of decks 1 and 2 with 4 decks: each knob drives its control
// at once (no side change yet, so no pickup). The crossfader is global.
{
    const eq = d => "[EqualizerRack1_[Channel" + d + "]_Effect1]";
    const cfx = d => "[QuickEffectRack1_[Channel" + d + "]]";
    const from = sets.length;
    cc14(0xB0, 0x04, 0.25);
    check("mixer: deck 1 TRIM -> [Channel1] pregain", near(params["[Channel1],pregain"], 0.25));
    cc14(0xB0, 0x07, 0.6);
    check("mixer: deck 1 EQ HI -> parameter3", near(params[eq(1) + ",parameter3"], 0.6));
    cc14(0xB0, 0x0B, 0.4);
    check("mixer: deck 1 EQ MID -> parameter2", near(params[eq(1) + ",parameter2"], 0.4));
    cc14(0xB1, 0x0F, 0.75);
    check("mixer: deck 2 EQ LOW -> parameter1", near(params[eq(2) + ",parameter1"], 0.75));
    cc14(0xB0, 0x13, 0.8);
    check("mixer: deck 1 fader -> [Channel1] volume", near(params["[Channel1],volume"], 0.8));
    cc14(0xB1, 0x13, 0.3);
    check("mixer: deck 2 fader -> [Channel2] volume", near(params["[Channel2],volume"], 0.3));
    cc14(0xB6, 0x17, 0.3);
    check("mixer: COLOR 1 -> [QuickEffectRack1_[Channel1]] super1", near(params[cfx(1) + ",super1"], 0.3));
    cc14(0xB6, 0x18, 0.7);
    check("mixer: COLOR 2 -> [QuickEffectRack1_[Channel2]] super1", near(params[cfx(2) + ",super1"], 0.7));
    cc14(0xB6, 0x1F, 0.9);
    check("mixer: crossfader -> [Master] crossfader", near(params["[Master],crossfader"], 0.9));
    check("mixer: strip messages of decks 1 and 2 do not move a side", !did(from, "[Skin]", "left_deck_alt") && !did(from, "[Skin]", "right_deck_alt"));
    // With 4 decks channel 3 is deck 3. A copy of deck 1's TRIM on channel 3
    // moves deck 3 only.
    cc14(0xB2, 0x04, 0.55);
    check("mixer: 4 decks, channel 3 TRIM moves [Channel3], not [Channel1]",
            near(params["[Channel3],pregain"], 0.55) && near(params["[Channel1],pregain"], 0.25));
}
// End of AI-generated text.

// Beat Loop mode: pad 5 (1/4 beat at scale 1, manual p.54) toggles a loop.
let n = sets.length;
send(0x97, 0x64, 0x7F);
check("beat loop pad 5 -> beatloop_0.25_toggle", did(n, "[Channel1]", "beatloop_0.25_toggle", 1));
check("beat loop never writes beatloop_toggle", !did(n, "[Channel1]", "beatloop_toggle"));
// AI-generated (Claude Code). Start of AI-generated text.
// SHIFT + pad in BEAT LOOP mode has no function in rekordbox.
n = sets.length;
send(0x98, 0x64, 0x7F);
send(0x98, 0x64, 0x00);
check("beat loop: SHIFT + pad sets no control", setsSince(n).length === 0);
n = sets.length;
send(0x97, 0x64, 0x7F);
check("beat loop: a plain pad still toggles the loop after SHIFT + pad", did(n, "[Channel1]", "beatloop_0.25_toggle", 1));
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// The pads are 1/64 to 2 beats at the start (manual p.54). PAGE doubles or
// halves them: PAGE right up to pads of 4 to 512 beats (the engine maximum),
// PAGE left never below 1/64.
{
    const g = "[Channel1]";
    const press = pad => { const from = sets.length; send(0x97, 0x60 + pad, 0x7F); send(0x97, 0x60 + pad, 0x00); return from; };
    P.decks[0].beatLoopScale = 1;
    check("beat loop: the pads are 1/64, 1/32, 1/16, 1/8, 1/4, 1/2, 1, 2 beats",
            JSON.stringify(P.beatLoopSizes) === JSON.stringify([1 / 64, 1 / 32, 1 / 16, 1 / 8, 1 / 4, 1 / 2, 1, 2]));
    check("beat loop pad 1 -> beatloop_0.015625_toggle", did(press(0), g, "beatloop_0.015625_toggle", 1));
    check("beat loop pad 8 -> beatloop_2_toggle", did(press(7), g, "beatloop_2_toggle", 1));
    send(0x90, 0x2A, 0x7F); // PAGE left at the start
    check("beat loop: PAGE left at the start keeps pad 1 at 1/64", did(press(0), g, "beatloop_0.015625_toggle", 1));
    for (let i = 0; i < 10; i++) {
        send(0x90, 0x32, 0x7F); // PAGE right
    }
    check("beat loop: PAGE right 10 times -> pad 8 is 512 beats, pad 1 is 4 beats",
            did(press(7), g, "beatloop_512_toggle", 1) && did(press(0), g, "beatloop_4_toggle", 1));
    send(0x90, 0x2A, 0x7F);
    check("beat loop: one PAGE left from the top -> pad 8 is 256 beats", did(press(7), g, "beatloop_256_toggle", 1));
    P.decks[0].beatLoopScale = 1;
}
// End of AI-generated text.

// Every size reachable through PAGE scaling exists in the engine.
const engineSizes = [0.015625, 0.03125, 0.0625, 0.125, 0.25, 0.5, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512];
let allExist = true;
for (let scale = 1; scale <= 256; scale *= 2) {
    for (const s of P.beatLoopSizes) {
        if (!engineSizes.includes(s * scale)) { allExist = false; console.log("  missing size", s * scale); }
    }
}
check("all PAGE-scaled loop sizes are engine sizes", allExist);

// Hot cue mode: page 1 and page 2 pads.
send(0x90, 0x1B, 0x7F); // HOT CUE mode button
n = sets.length;
send(0x97, 0x00, 0x7F);
check("pad 1 -> hotcue_1_activate", did(n, "[Channel1]", "hotcue_1_activate", 1));
n = sets.length;
send(0x97, 0x08, 0x7F);
check("page 2 pad 1 -> hotcue_9_activate", did(n, "[Channel1]", "hotcue_9_activate", 1));
n = sets.length;
send(0x97, 0x0F, 0x7F);
check("page 2 pad 8 -> hotcue_16_activate", did(n, "[Channel1]", "hotcue_16_activate", 1));
n = sets.length;
send(0x98, 0x0A, 0x7F);
check("SHIFT + page 2 pad 3 -> hotcue_11_clear", did(n, "[Channel1]", "hotcue_11_clear", 1));
n = sets.length;
send(0x99, 0x09, 0x7F); // deck 2 pads
check("deck 2 page 2 pad 2 -> [Channel2] hotcue_10_activate", did(n, "[Channel2]", "hotcue_10_activate", 1));

// PAGE in hot cue mode changes nothing in the engine.
n = sets.length;
send(0x90, 0x2C, 0x7F);
send(0x90, 0x24, 0x7F);
const touched = setsSince(n).filter(s => s[0] === "[Channel1]");
check("PAGE in hot cue mode does not touch the deck (" + JSON.stringify(touched) + ")", touched.length === 0);

// Hot cue 12 set -> LED on page-2 note 0x0B.
let l = leds.length;
engine.setValue("[Channel1]", "hotcue_12_status", 1);
check("hotcue_12 LED on note 0x0B", leds.slice(l).some(m => m[0] === 0x97 && m[1] === 0x0B && m[2] > 0));

// Memory cue CALL buttons still call memory cues.
check("CALL buttons still bound", (handlers[0x90 * 0x80 + 0x51] || []).length > 0 && (handlers[0x90 * 0x80 + 0x53] || []).length > 0);

// SHIFT + BROWSE: right zooms in (zoom_down), left zooms out (zoom_up).
n = sets.length;
send(0xB6, 0x64, 0x01);
check("SHIFT + browse right -> waveform_zoom_down", did(n, "[Channel1]", "waveform_zoom_down", 1) && !did(n, "[Channel1]", "waveform_zoom_up"));
n = sets.length;
send(0xB6, 0x64, 0x7F);
check("SHIFT + browse left -> waveform_zoom_up", did(n, "[Channel1]", "waveform_zoom_up", 1) && !did(n, "[Channel1]", "waveform_zoom_down"));

// Key shift mode (SHIFT + SAMPLER = 0x6F): manual layout, PAGE moves 8.
send(0x90, 0x6F, 0x7F);
n = sets.length;
send(0x97, 0x70, 0x7F);
check("key shift pad 1 -> pitch +4", did(n, "[Channel1]", "pitch", 4));
n = sets.length;
send(0x97, 0x74, 0x7F);
check("key shift pad 5 -> pitch 0", did(n, "[Channel1]", "pitch", 0));
n = sets.length;
send(0x90, 0x2B, 0x7F); // PAGE left in key shift mode
check("PAGE in key shift mode does not step the key", !did(n, "[Channel1]", "pitch_down") && !did(n, "[Channel1]", "pitch_up"));
n = sets.length;
send(0x97, 0x77, 0x7F);
check("after PAGE left, pad 8 -> pitch -5", did(n, "[Channel1]", "pitch", -5));

// SHIFT + RELOOP/EXIT is not "reloop and stop".
n = sets.length;
send(0x90, 0x50, 0x7F);
check("SHIFT + RELOOP/EXIT sends no reloop_andstop", !did(n, "[Channel1]", "reloop_andstop"));

// Keyboard mode: first pad picks the hot cue (and sets it if empty).
send(0x90, 0x69, 0x7F); // SHIFT + HOT CUE = keyboard mode
n = sets.length;
send(0x97, 0x42, 0x7F);
send(0x97, 0x42, 0x00);
check("keyboard: first pad 3 sets hot cue 3, plays nothing", did(n, "[Channel1]", "hotcue_3_set", 1) && !did(n, "[Channel1]", "pitch"));
n = sets.length;
send(0x97, 0x40, 0x7F);
check("keyboard: next pad 1 plays hot cue 3 at +4", did(n, "[Channel1]", "pitch", 4) && did(n, "[Channel1]", "hotcue_3_activate", 1));
send(0x97, 0x40, 0x00);
engine.setValue("[Channel1]", "hotcue_5_status", 1);
send(0x90, 0x69, 0x7F); // pick again
n = sets.length;
send(0x97, 0x44, 0x7F);
check("keyboard: re-pick existing hot cue 5 does not overwrite it", !did(n, "[Channel1]", "hotcue_5_set"));
// AI-generated (Claude Code). Start of AI-generated text.
// A.HOT CUE off: the pads are empty (status 0) although the track has a hot
// cue there. The first pad must show the cues (hotcues_load) before it reads
// the status, else it would move the stored cue to the play position.
engine.makeConnection("[Channel1]", "hotcues_load", v => {
    if (v > 0) {
        values["[Channel1],hotcue_6_status"] = 1; // the hidden cue shows
    }
});
send(0x90, 0x69, 0x7F); // pick again
n = sets.length;
send(0x97, 0x45, 0x7F);
send(0x97, 0x45, 0x00);
const loadAt = sets.findIndex((s, i) => i >= n && s[0] === "[Channel1]" && s[1] === "hotcues_load" && s[2] === 1);
check("keyboard: hidden hot cue 6 is shown first (hotcues_load 1, 0)",
        loadAt >= 0 && did(n, "[Channel1]", "hotcues_load", 0));
check("keyboard: hidden hot cue 6 is not overwritten", !did(n, "[Channel1]", "hotcue_6_set"));
send(0x90, 0x69, 0x7F); // pick again
n = sets.length;
send(0x97, 0x46, 0x7F);
send(0x97, 0x46, 0x00);
const loadAt7 = sets.findIndex((s, i) => i >= n && s[1] === "hotcues_load" && s[2] === 1);
const setAt7 = sets.findIndex((s, i) => i >= n && s[1] === "hotcue_7_set");
check("keyboard: empty pad 7 shows the cues before it sets hot cue 7",
        loadAt7 >= 0 && setAt7 > loadAt7);
// End of AI-generated text.

// SLIP REVERSE: held -> reverseroll; ends after 8 beats; release stops the timer.
values["[Channel1],bpm"] = 120;
n = sets.length;
send(0x90, 0x15, 0x7F);
const t = Object.values(timers).pop();
check("slip reverse on, 8-beat timer = 4000 ms at 120 BPM", did(n, "[Channel1]", "reverseroll", 1) && t && Math.round(t.ms) === 4000);
n = sets.length;
if (t) { t.cb(); }
check("timer ends slip reverse while held", did(n, "[Channel1]", "reverseroll", 0));
send(0x90, 0x15, 0x00);
send(0x90, 0x15, 0x7F);
const live = Object.keys(timers).length;
send(0x90, 0x15, 0x00);
check("release stops the 8-beat timer", Object.keys(timers).length === live - 1);

// TRACK SEARCH + jog (CC 0x29): moves the play position.
values["[Channel1],duration"] = 300;
values["[Channel1],playposition"] = 0.5;
n = sets.length;
send(0xB0, 0x29, 0x40 + 54); // 54 ticks forward
const pos = values["[Channel1],playposition"];
check("super fast search moves forward (" + pos.toFixed(5) + ")", did(n, "[Channel1]", "playposition") && pos > 0.5);

// MASTER, BOOTH and HEADPHONES knobs drive Mix Two with both audio targets
// (the deck does not apply them to Mix Two's sound).
for (const target of [1, 0]) {
    values["[Master],audio_target"] = target;
    const name = target ? "HARDWARE" : "PC";
    for (const [cc, key] of [[0x08, "gain"], [0x09, "booth_gain"], [0x0C, "headMix"], [0x0D, "headGain"]]) {
        n = sets.length;
        send(0xB6, cc, 0x30); send(0xB6, cc + 0x20, 0x00);
        check(name + " target: knob B6 " + cc.toString(16) + " -> [Master] " + key, did(n, "[Master]", key));
    }
}
n = sets.length;
send(0xB6, 0x08, 0x40); send(0xB6, 0x28, 0x00);
send(0xB6, 0x0C, 0x40); send(0xB6, 0x2C, 0x00);
send(0xB6, 0x0D, 0x40); send(0xB6, 0x2D, 0x00);
check("MASTER LEVEL -> [Master] gain", did(n, "[Master]", "gain"));
check("HEADPHONES MIXING -> [Master] headMix", did(n, "[Master]", "headMix"));
check("HEADPHONES LEVEL -> [Master] headGain", did(n, "[Master]", "headGain"));

// Sound Color FX: FILTER at start; presses go to the engine's press controls.
check("no CFX selected at start (as rekordbox)", !values["[SoundColorFX],cfx4"] && !values["[SoundColorFX],cfx1"]);
n = sets.length;
send(0x96, 0x00, 0x7F); send(0x96, 0x00, 0x00);
check("DUB ECHO -> cfx1_press", did(n, "[SoundColorFX]", "cfx1_press", 1) && !did(n, "[SoundColorFX]", "cfx1_press_shift", 1));
n = sets.length;
send(0x96, 0x09, 0x7F); send(0x96, 0x09, 0x00);
check("SHIFT + SWEEP -> cfx2_press_shift", did(n, "[SoundColorFX]", "cfx2_press_shift", 1));
check("the script sets no cfx state itself on a press", !did(n, "[SoundColorFX]", "cfx2"));
check("the script loads no chain preset itself", !sets.some(x => x[1] === "loaded_chain_preset"));
l = leds.length;
engine.setValue("[SoundColorFX]", "cfx2", 1);
const cfxLedNotes = [0x00, 0x01, 0x02, 0x03, 0x08, 0x09, 0x0A, 0x0B];
check("no CFX LED output (the deck ignores it in general-MIDI mode)",
    !leds.some(m => m[0] === 0x96 && cfxLedNotes.indexOf(m[1]) >= 0));

// BEAT FX channel selector in 2-channel mixer mode: 0x1C-0x1F = one channel each.
const unitGroup = "[EffectRack1_EffectUnit1]";
const assigned = () => ["[Channel1]", "[Channel2]", "[Channel3]", "[Channel4]", "[Master]"]
    .filter(g => values[unitGroup + ",group_" + g + "_enable"] === 1);
send(0x94, 0x1C, 0x7F);
check("selector 1 (0x1C) -> channel 1 only (" + assigned() + ")", assigned().join() === "[Channel1]");
send(0x94, 0x1D, 0x7F);
check("selector 2 (0x1D) -> channel 2 only", assigned().join() === "[Channel2]");
send(0x94, 0x1E, 0x7F);
check("selector 3 (0x1E) -> channel 3 only", assigned().join() === "[Channel3]");
send(0x94, 0x14, 0x7F);
check("selector M (0x14) -> master only", assigned().join() === "[Master]");

// BEAT FX: LEVEL/DEPTH -> the slot's meta knob; BEAT > steps the beat
// fraction (parameter1) by one step; SHIFT + BEAT < resets it.
const fxSlot = "[EffectRack1_EffectUnit1_Effect1]";
n = sets.length;
send(0xB4, 0x02, 0x40); send(0xB4, 0x22, 0x00);
check("LEVEL/DEPTH -> slot meta", did(n, fxSlot, "meta"));
check("LEVEL/DEPTH -> depth (parameter2) directly, past soft takeover", did(n, fxSlot, "parameter2"));
n = sets.length;
engine.setValue(fxSlot, "loaded_effect", 3); // FX SELECT loads a new effect
check("a new effect takes the knob's position", did(n, fxSlot, "parameter2"));
// AI-generated (Claude Code). Start of AI-generated text.
// BEAT FX SELECT positions 0x20-0x2D load the Beat FX printed on the deck by
// identity: beatfx_select takes the rekordbox roster number of that effect.
{
    const table = [24, 2, 15, 4, 5, 6, 21, 8, 9, 10, 11, 12, 22, 23];
    let allRight = true;
    for (let p = 0; p < 14; p++) {
        const from = sets.length;
        send(0x94, 0x20 + p, 0x7F);
        const writes = setsSince(from).filter(s => s[0] === fxSlot && s[1] === "beatfx_select");
        if (writes.length !== 1 || writes[0][2] !== table[p] || did(from, fxSlot, "loaded_effect")) {
            allRight = false;
            console.log("  FX SELECT position", p, JSON.stringify(writes));
        }
    }
    check("FX SELECT 0x20-0x2D -> beatfx_select 24, 2, 15, 4, 5, 6, 21, 8, 9, 10, 11, 12, 22, 23; no loaded_effect", allRight);
    n = sets.length;
    send(0x94, 0x25, 0x00);
    check("FX SELECT: a value of 0 writes nothing", setsSince(n).length === 0);
}
// End of AI-generated text.
n = sets.length;
send(0x94, 0x4B, 0x7F);
// AI-generated (Claude Code). Start of AI-generated text.
// BEAT < and BEAT > move the beat parameter by one step, whatever its number
// of steps: 9 (most Beat FX), 11 (FLANGER, PHASER) or 22 (ENIGMA JET,
// MOBIUS). SHIFT + BEAT < sets the default (1 beat). The mock keeps the
// value of the parameter inside its range, as the real control does.
const beatKey = key(fxSlot, "parameter1");
const beatValue = () => engine.getValue(fxSlot, "parameter1");
[{steps: 9, def: 4}, {steps: 11, def: 4}, {steps: 22, def: 15}].forEach(c => {
    const label = c.steps + "-step beat parameter: ";
    ranges[beatKey] = {min: 0, max: c.steps - 1, def: c.def};
    values[beatKey] = c.def;
    send(0x94, 0x4B, 0x7F);
    check(label + "BEAT > moves one step up", beatValue() === c.def + 1);
    send(0x94, 0x4A, 0x7F);
    send(0x94, 0x4A, 0x7F);
    check(label + "BEAT < moves one step down", beatValue() === c.def - 1);
    values[beatKey] = c.steps - 1;
    send(0x94, 0x4B, 0x7F);
    check(label + "BEAT > at the last step does not move or wrap", beatValue() === c.steps - 1);
    send(0x94, 0x4A, 0x7F);
    check(label + "BEAT < from the last step moves one step down", beatValue() === c.steps - 2);
    values[beatKey] = 0;
    send(0x94, 0x4A, 0x7F);
    check(label + "BEAT < at the first step does not move or wrap", beatValue() === 0);
    send(0x94, 0x4B, 0x7F);
    check(label + "BEAT > from the first step moves one step up", beatValue() === 1);
    values[beatKey] = c.steps - 1;
    send(0x94, 0x66, 0x7F);
    check(label + "SHIFT + BEAT < sets the default (1 beat)", beatValue() === c.def);
    values[beatKey] = 0;
    send(0x94, 0x66, 0x7F);
    check(label + "SHIFT + BEAT < from the first step sets the default", beatValue() === c.def);
});
n = sets.length;
send(0x94, 0x4B, 0x7F);
check("BEAT > writes the raw value of parameter1, not a normalised one",
        did(n, fxSlot, "parameter1") && !setsSince(n).some(x => x[1] === "parameter1" && x[2] > 21));
delete ranges[beatKey];
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// SHIFT + BEAT > is one tap of the Beat FX tempo (fx_bpm_tap on the Beat FX
// unit). SHIFT + BEAT < returns to AUTO (fx_bpm_mode 0) and still resets the
// beat value (parameter1).
n = sets.length;
send(0x94, 0x6B, 0x7F);
check("SHIFT + BEAT > sets fx_bpm_tap to 1 on the Beat FX unit", did(n, unitGroup, "fx_bpm_tap", 1));
check("SHIFT + BEAT > sets fx_bpm_tap back to 0", values[key(unitGroup, "fx_bpm_tap")] === 0);
n = sets.length;
send(0x94, 0x6B, 0x00);
check("releasing SHIFT + BEAT > does not tap", !did(n, unitGroup, "fx_bpm_tap"));
values[key(unitGroup, "fx_bpm_mode")] = 1;
n = sets.length;
send(0x94, 0x66, 0x7F);
check("SHIFT + BEAT < sets fx_bpm_mode to 0", did(n, unitGroup, "fx_bpm_mode", 0));
check("SHIFT + BEAT < still resets parameter1", did(n, fxSlot, "parameter1"));
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// The deck shown on each side follows the deck that sends messages.
check("init: both deck sides are 0", initialAlt[0] === 0 && initialAlt[1] === 0);
n = sets.length;
send(0x92, 0x0B, 0x7F);
check("deck 3 message -> left_deck_alt 1", values["[Skin],left_deck_alt"] === 1 && did(n, "[Skin]", "left_deck_alt", 1));
check("deck 3 message leaves the right side", !did(n, "[Skin]", "right_deck_alt"));
n = sets.length;
send(0x92, 0x0C, 0x7F);
check("same side again writes nothing", !did(n, "[Skin]", "left_deck_alt"));
send(0x90, 0x0B, 0x7F);
check("deck 1 message -> left_deck_alt 0", values["[Skin],left_deck_alt"] === 0);
send(0x93, 0x0B, 0x7F);
check("deck 4 message -> right_deck_alt 1", values["[Skin],right_deck_alt"] === 1);
send(0x91, 0x0B, 0x7F);
check("deck 2 message -> right_deck_alt 0", values["[Skin],right_deck_alt"] === 0);
send(0x90, 0x56, 0x7F);
check("note 0x56 on channel 1 -> left_deck_alt 1", values["[Skin],left_deck_alt"] === 1);
send(0x92, 0x55, 0x7F);
check("note 0x55 on channel 3 -> left_deck_alt 0", values["[Skin],left_deck_alt"] === 0);
send(0x91, 0x56, 0x7F);
check("note 0x56 on channel 2 -> right_deck_alt 1", values["[Skin],right_deck_alt"] === 1);
send(0x93, 0x55, 0x7F);
check("note 0x55 on channel 4 -> right_deck_alt 0", values["[Skin],right_deck_alt"] === 0);
send(0x92, 0x57, 0x7F);
send(0x93, 0x46, 0x7F);
check("LINE/PHONO notes do not switch a side", values["[Skin],left_deck_alt"] === 0 && values["[Skin],right_deck_alt"] === 0);
// The mixer strip of channel 3 does not move the left side: only the deck
// section does.
const mixerOnly = [
    [0xB2, 0x13], [0xB2, 0x33], // channel fader MSB / LSB
    [0xB2, 0x04], [0xB2, 0x24], // TRIM
    [0xB2, 0x07], [0xB2, 0x27], [0xB2, 0x0B], [0xB2, 0x2B], [0xB2, 0x0F], [0xB2, 0x2F], // EQ
    [0x92, 0x54], // CUE (headphones)
    [0x92, 0x66], [0x92, 0x52], // fader start
];
n = sets.length;
for (const [st, no] of mixerOnly) {
    send(st, no, 0x7F);
    send(st, no, 0x00);
}
check("channel 3 fader CC 0xB2 0x13 does not move left_deck_alt",
        values["[Skin],left_deck_alt"] === 0 && !did(n, "[Skin]", "left_deck_alt"));
check("channel 3 mixer strip still sets volume", did(n, "[Channel3]", "volume"));
send(0xB2, 0x21, 0x41);
check("deck 3 jog CC -> left_deck_alt 1", values["[Skin],left_deck_alt"] === 1);
send(0x90, 0x0B, 0x7F);
send(0x92, 0x0B, 0x7F);
check("deck 3 PLAY note -> left_deck_alt 1", values["[Skin],left_deck_alt"] === 1);
send(0x91, 0x56, 0x7F);
send(0xB2, 0x21, 0x41);
check("deck 3 CC message keeps left_deck_alt 1", values["[Skin],left_deck_alt"] === 1);
P.shutdown();
check("shutdown leaves the sides and clears ddj800_connected",
        values["[Skin],left_deck_alt"] === 1 && values["[Skin],right_deck_alt"] === 1 && values["[Skin],ddj800_connected"] === 0);
check("shutdown puts the mic state back to its defaults",
        engine.getValue("[Skin]", "ddj800_mic_on") === 0
        && engine.getValue("[Skin]", "ddj800_mic1_level") === 0
        && engine.getValue("[Skin]", "ddj800_mic2_level") === 0
        && engine.getValue("[Skin]", "ddj800_mic_eq_hi") === 0.5
        && engine.getValue("[Skin]", "ddj800_mic_eq_low") === 0.5);
// Fewer than 3 decks: the sides stay 0.
values["[App],num_decks"] = 2;
values["[Skin],left_deck_alt"] = 1;
for (const k of Object.keys(handlers)) delete handlers[k];
P.init("DDJ-800", false);
send(0x91, 0x0B, 0x7F);
check("2 decks: sides stay 0", values["[Skin],left_deck_alt"] === 0 && values["[Skin],right_deck_alt"] === 0);
params["[Channel2],volume"] = 0.2;
send(0x91, 0x0B, 0x7F);
cc14(0xB1, 0x13, 0.98);
check("2 decks: fader acts at once, no pickup", near(params["[Channel2],volume"], 0.98));
// AI-generated (Claude Code). Start of AI-generated text.
cc14(0xB0, 0x04, 0.35);
check("2 decks: deck 1 TRIM -> [Channel1] pregain", near(params["[Channel1],pregain"], 0.35));
cc14(0xB1, 0x0B, 0.45);
check("2 decks: deck 2 EQ MID -> parameter2", near(params["[EqualizerRack1_[Channel2]_Effect1],parameter2"], 0.45));
cc14(0xB6, 0x18, 0.65);
check("2 decks: COLOR 2 -> super1", near(params["[QuickEffectRack1_[Channel2]],super1"], 0.65));
cc14(0xB6, 0x1F, 0.1);
check("2 decks: crossfader -> [Master] crossfader", near(params["[Master],crossfader"], 0.1));
check("2 decks: channel 3 TRIM has no handler, so a copy of deck 1 does nothing",
        !(handlers[0xB2 * 0x80 + 0x04] || []).length && !(handlers[0xB2 * 0x80 + 0x24] || []).length);
// End of AI-generated text.
values["[App],num_decks"] = 4;
for (const k of Object.keys(handlers)) delete handlers[k];
P.init("DDJ-800", false);
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// The deck mixes the mic in hardware. The mapping only publishes its state
// to the skin, and never drives talk-over.
send(0xB6, 0x05, 0x7F); check("MSB alone leaves MIC 1 alone", engine.getValue("[Skin]", "ddj800_mic1_level") === 0);
send(0xB6, 0x25, 0x7F); check("MIC 1 full", engine.getValue("[Skin]", "ddj800_mic1_level") === 1);
send(0xB6, 0x06, 0x40); send(0xB6, 0x26, 0x00); check("MIC 2 half", Math.abs(engine.getValue("[Skin]", "ddj800_mic2_level") - 0.5) < 0.001);
send(0xB6, 0x07, 0x7F); send(0xB6, 0x27, 0x7F); check("EQ HI", engine.getValue("[Skin]", "ddj800_mic_eq_hi") === 1);
send(0xB6, 0x0F, 0x00); send(0xB6, 0x2F, 0x00); check("EQ LOW", engine.getValue("[Skin]", "ddj800_mic_eq_low") === 0);
send(0x96, 0x6B, 0x7F); check("MIC on", engine.getValue("[Skin]", "ddj800_mic_on") === 1);
send(0x96, 0x6A, 0x00); check("value 0 on the OFF note does not act", engine.getValue("[Skin]", "ddj800_mic_on") === 1);
send(0x96, 0x6A, 0x7F); check("MIC off", engine.getValue("[Skin]", "ddj800_mic_on") === 0);
check("MIC never drives talkover", !sets.some(s => s[0] === "[Microphone]" && s[1] === "talkover"));
// Shutdown after mic messages: on, levels and EQ go back to their defaults.
send(0x96, 0x6B, 0x7F);
check("mic state is not at its defaults before shutdown",
        engine.getValue("[Skin]", "ddj800_mic_on") === 1
        && engine.getValue("[Skin]", "ddj800_mic1_level") === 1
        && engine.getValue("[Skin]", "ddj800_mic2_level") > 0
        && engine.getValue("[Skin]", "ddj800_mic_eq_hi") === 1
        && engine.getValue("[Skin]", "ddj800_mic_eq_low") === 0);
P.shutdown();
check("shutdown after mic messages resets on, levels and EQ",
        engine.getValue("[Skin]", "ddj800_mic_on") === 0
        && engine.getValue("[Skin]", "ddj800_mic1_level") === 0
        && engine.getValue("[Skin]", "ddj800_mic2_level") === 0
        && engine.getValue("[Skin]", "ddj800_mic_eq_hi") === 0.5
        && engine.getValue("[Skin]", "ddj800_mic_eq_low") === 0.5);
for (const k of Object.keys(handlers)) delete handlers[k];
P.init("DDJ-800", false);
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Soft takeover of the mixer strip after a side changes its deck. A deck
// waits for pickup until its physical control reaches the software value.
const stripOf = deck => ({
    group: "[Channel" + (deck + 1) + "]",
    eq: "[EqualizerRack1_[Channel" + (deck + 1) + "]_Effect1]",
    cfx: "[QuickEffectRack1_[Channel" + (deck + 1) + "]]",
});
const faderParam = deck => params[stripOf(deck).group + ",volume"];
// The position report at start: the selected deck takes its values at once.
cc14(0xB0, 0x13, 0.5);
check("start report: deck 1 fader acts at once", near(faderParam(0), 0.5));
const startTimer = Object.values(timers).filter(tm => tm.oneShot).pop();
check("start report window is a one-shot timer", !!startTimer);
// A side change inside the window is part of the report: no pickup.
send(0x92, 0x0B, 0x7F);
cc14(0xB2, 0x13, 0.9);
check("start report: deck 3 selected by the report acts at once", near(faderParam(2), 0.9));
send(0x90, 0x0B, 0x7F);
if (startTimer) { startTimer.cb(); }
cc14(0xB0, 0x13, 0.6);
check("no switch: fader acts at once", near(faderParam(0), 0.6));
cc14(0xB0, 0x13, 1.0);
check("no switch: fader at 1.0 acts at once", near(faderParam(0), 1.0));

// Switch left from deck 1 to deck 3 (software values 0.2, 0.3, 0.4, 0.6).
params["[Channel3],volume"] = 0.2;
params["[Channel3],pregain"] = 0.3;
params[stripOf(2).eq + ",parameter3"] = 0.4;
params[stripOf(2).cfx + ",super1"] = 0.6;
send(0x92, 0x0B, 0x7F);
check("deck 3 shown after the switch", values["[Skin],left_deck_alt"] === 1);
n = sets.length;
cc14(0xB2, 0x13, 0.98);
check("switch: fader at 0.98 does not change deck 3 volume", near(faderParam(2), 0.2) && !did(n, "[Channel3]", "volume"));
cc14(0xB2, 0x13, 0.5);
check("switch: fader at 0.5 still waits", near(faderParam(2), 0.2));
cc14(0xB2, 0x13, 0.1);
check("switch: fader crosses 0.2 and deck 3 follows", near(faderParam(2), 0.1));
cc14(0xB2, 0x13, 0.5);
check("switch: later message at 0.5 sets 0.5", near(faderParam(2), 0.5));
// Each control waits on its own.
cc14(0xB2, 0x04, 0.9);
check("switch: TRIM at 0.9 waits", near(params["[Channel3],pregain"], 0.3));
cc14(0xB2, 0x04, 0.31);
check("switch: TRIM close to 0.3 takes over", near(params["[Channel3],pregain"], 0.31));
cc14(0xB2, 0x04, 0.8);
check("switch: TRIM follows after takeover", near(params["[Channel3],pregain"], 0.8));
cc14(0xB2, 0x07, 0.0);
check("switch: EQ HI at 0.0 waits", near(params[stripOf(2).eq + ",parameter3"], 0.4));
cc14(0xB2, 0x07, 0.7);
check("switch: EQ HI crosses 0.4 and follows", near(params[stripOf(2).eq + ",parameter3"], 0.7));
send(0xB6, 0x19, 0x7F); send(0xB6, 0x39, 0x7F);
check("switch: COLOR at 1.0 waits", near(params[stripOf(2).cfx + ",super1"], 0.6));
cc14(0xB6, 0x19, 0.2);
check("switch: COLOR crosses 0.6 and follows", near(params[stripOf(2).cfx + ",super1"], 0.2));
// The other deck of the side and the other side keep acting at once.
cc14(0xB1, 0x13, 0.4);
check("switch left: deck 2 on the right side acts at once", near(faderParam(1), 0.4));
// Switch back: deck 1 waits for pickup too.
params["[Channel1],volume"] = 0.7;
send(0x90, 0x0B, 0x7F);
cc14(0xB0, 0x13, 0.05);
check("switch back: deck 1 fader at 0.05 waits", near(faderParam(0), 0.7));
cc14(0xB0, 0x13, 0.8);
check("switch back: deck 1 fader crosses 0.7 and follows", near(faderParam(0), 0.8));
// The fader stands at 0.3 on deck 1; deck 3 has 0.2. The first message after
// the switch is 0.1: the fader jumped over 0.2 between two messages.
cc14(0xB0, 0x13, 0.3);
params["[Channel3],volume"] = 0.2;
send(0x92, 0x0B, 0x7F);
cc14(0xB2, 0x13, 0.1);
check("switch: first message after a jump over the value picks up (crossing seen across the switch)",
        near(faderParam(2), 0.1));
// Deck 4 was never touched by the strip: the first switch is soft too.
params["[Channel4],volume"] = 0.2;
send(0x93, 0x0B, 0x7F);
cc14(0xB3, 0x13, 0.95);
check("never touched deck 4: first fader value does not jump", near(faderParam(3), 0.2));
// Same deck again: no new pickup.
cc14(0xB3, 0x13, 0.1);
cc14(0xB3, 0x13, 0.9);
send(0x93, 0x0C, 0x7F);
cc14(0xB3, 0x13, 0.95);
check("same deck message does not start a new pickup", near(faderParam(3), 0.95));
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Sampler pads as rekordbox has them: the left decks play slots 1-8 of the
// bank, the right decks slots 9-16, one bank of 16 slots for the controller.
// A plain pad plays a loaded slot; SHIFT + pad stops a playing slot or loads
// an empty one.
const SAMPLER_MODE_BUTTON = 0x22, SAMPLER_PAD = 0x30;
const samplerPad = (deck, pad, shift) => send(0x97 + deck * 2 + (shift ? 1 : 0), SAMPLER_PAD + pad, 0x7F);
const samplerPadUp = (deck, pad) => send(0x97 + deck * 2, SAMPLER_PAD + pad, 0x00);
const setNumSamplers = count => { values["[App],num_samplers"] = count; };
const shiftPageLeft = deck => send(0x90 + deck, 0x04, 0x7F);
const shiftPageRight = deck => send(0x90 + deck, 0x7C, 0x7F);
// AI-generated (Claude Code). Start of AI-generated text.
// A plain pad on a loaded slot pushes [SamplerN],sampler_pad (the engine plays
// the slot from its start; the release matters for the gate).
const samplerPlayed = (from, i) => did(from, "[Sampler" + i + "]", "sampler_pad", 1);
// End of AI-generated text.
const lastPadLed = (deck, pad) => {
    const m = leds.filter(x => x[0] === 0x97 + deck * 2 && x[1] === SAMPLER_PAD + pad).pop();
    return m ? m[2] > 0 : null;
};
for (let d = 0; d < 4; d++) {
    send(0x90 + d, SAMPLER_MODE_BUTTON, 0x7F);
}
for (let i = 1; i <= 64; i++) {
    values["[Sampler" + i + "],track_loaded"] = 0;
    values["[Sampler" + i + "],play"] = 0;
}
n = sets.length;
samplerPad(0, 0);
check("sampler: plain pad on an empty slot sends nothing", setsSince(n).length === 0);
n = sets.length;
samplerPad(0, 0);
check("sampler: plain pad on an empty slot does not load a track", !did(n, "[Sampler1]", "LoadSelectedTrack"));
for (const i of [1, 9, 16]) {
    values["[Sampler" + i + "],track_loaded"] = 1;
}
n = sets.length;
samplerPad(0, 0);
check("sampler: deck 1 pad 1 -> [Sampler1] cue_gotoandplay", samplerPlayed(n, 1));
n = sets.length;
samplerPad(1, 0);
check("sampler: deck 2 pad 1 -> [Sampler9] cue_gotoandplay", samplerPlayed(n, 9));
n = sets.length;
samplerPad(1, 7);
check("sampler: deck 2 pad 8 -> [Sampler16] cue_gotoandplay", samplerPlayed(n, 16));
n = sets.length;
samplerPad(2, 0);
check("sampler: deck 3 pad 1 -> [Sampler1]", samplerPlayed(n, 1));
n = sets.length;
samplerPad(3, 0);
check("sampler: deck 4 pad 1 -> [Sampler9]", samplerPlayed(n, 9));
values["[Sampler1],play"] = 1;
n = sets.length;
samplerPad(0, 0);
check("sampler: a plain pad on a playing slot starts it again", samplerPlayed(n, 1) && !did(n, "[Sampler1]", "cue_gotoandstop"));
n = sets.length;
samplerPadUp(0, 0);
// AI-generated (Claude Code). Start of AI-generated text.
check("sampler: pad release -> sampler_pad 0 on the same slot, nothing else",
        did(n, "[Sampler1]", "sampler_pad", 0) && setsSince(n).length === 1);
// End of AI-generated text.

// SHIFT + pad.
n = sets.length;
samplerPad(0, 0, true);
check("sampler: SHIFT + pad on a playing slot -> cue_gotoandstop", did(n, "[Sampler1]", "cue_gotoandstop", 1) && !did(n, "[Sampler1]", "LoadSelectedTrack"));
values["[Sampler1],play"] = 0;
n = sets.length;
samplerPad(0, 0, true);
check("sampler: SHIFT + pad on a loaded slot that does not play does nothing", setsSince(n).length === 0);
n = sets.length;
samplerPad(0, 1, true);
check("sampler: SHIFT + pad on an empty slot -> LoadSelectedTrack", did(n, "[Sampler2]", "LoadSelectedTrack", 1) && !did(n, "[Sampler2]", "cue_gotoandstop"));
n = sets.length;
samplerPad(1, 1, true);
check("sampler: SHIFT + pad on deck 2 pad 2 loads [Sampler10]", did(n, "[Sampler10]", "LoadSelectedTrack", 1));

// One shared bank of 16 slots.
setNumSamplers(64);
for (const i of [17, 25, 33, 49]) {
    values["[Sampler" + i + "],track_loaded"] = 1;
}
l = leds.length;
shiftPageRight(0);
const bankLeds = leds.slice(l);
n = sets.length;
samplerPad(0, 0);
check("sampler: 64 samplers, SHIFT + PAGE right -> deck 1 pad 1 is [Sampler17]", samplerPlayed(n, 17));
n = sets.length;
samplerPad(1, 0);
check("sampler: the bank is shared -> deck 2 pad 1 is [Sampler25]", samplerPlayed(n, 25));
n = sets.length;
samplerPad(2, 0);
check("sampler: the bank is shared -> deck 3 pad 1 is [Sampler17]", samplerPlayed(n, 17));
check("sampler: bank change refreshes the pad LEDs of every deck in sampler mode",
        [0x97, 0x99, 0x9B, 0x9D].every(st => bankLeds.some(m => m[0] === st)));
check("sampler: bank 1 LEDs: deck 1 pad 1 on, deck 2 pad 1 on, deck 1 pad 2 off",
        bankLeds.some(m => m[0] === 0x97 && m[1] === SAMPLER_PAD && m[2] > 0) &&
        bankLeds.some(m => m[0] === 0x99 && m[1] === SAMPLER_PAD && m[2] > 0) &&
        !bankLeds.some(m => m[0] === 0x97 && m[1] === SAMPLER_PAD + 1 && m[2] > 0));
send(0x91, 0x2F, 0x7F); // plain PAGE right in sampler mode, on deck 2
n = sets.length;
samplerPad(0, 0);
check("sampler: PAGE right in sampler mode steps the shared bank -> [Sampler33]", samplerPlayed(n, 33));
shiftPageRight(2);
shiftPageRight(3);
n = sets.length;
samplerPad(0, 0);
check("sampler: four steps right return to bank 0 -> [Sampler1]", samplerPlayed(n, 1));
shiftPageLeft(0);
n = sets.length;
samplerPad(0, 0);
check("sampler: one step left from bank 0 gives the last bank -> [Sampler49]", samplerPlayed(n, 49));
shiftPageRight(0);
setNumSamplers(16);
shiftPageRight(0);
n = sets.length;
samplerPad(0, 0);
check("sampler: 16 samplers, SHIFT + PAGE right keeps bank 0", samplerPlayed(n, 1));
shiftPageLeft(0);
n = sets.length;
samplerPad(1, 0);
check("sampler: 16 samplers, SHIFT + PAGE left keeps bank 0", samplerPlayed(n, 9));

// A slot that does not exist.
setNumSamplers(8);
n = sets.length;
samplerPad(1, 0);
samplerPad(1, 0, true);
check("sampler: 8 samplers, a right-deck pad sends nothing", setsSince(n).length === 0);
send(0x91, SAMPLER_MODE_BUTTON, 0x7F);
check("sampler: 8 samplers, the LED of a right-deck pad is off", lastPadLed(1, 0) === false);
setNumSamplers(16);

// LEDs.
values["[Sampler1],track_loaded"] = 0;
values["[Sampler9],track_loaded"] = 0;
send(0x90, SAMPLER_MODE_BUTTON, 0x7F);
send(0x91, SAMPLER_MODE_BUTTON, 0x7F);
l = leds.length;
engine.setValue("[Sampler9]", "track_loaded", 1);
const slotLeds = leds.slice(l);
check("sampler: loaded [Sampler9] lights deck 2 pad 1",
        slotLeds.some(m => m[0] === 0x99 && m[1] === SAMPLER_PAD && m[2] > 0));
check("sampler: loaded [Sampler9] does not light deck 1 pad 1",
        !slotLeds.some(m => m[0] === 0x97 && m[1] === SAMPLER_PAD && m[2] > 0));
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Sampler bank hardening. The bank is always valid when a slot is computed.
const bankOf = () => P.samplerBank;
const resetSamplers = count => {
    setNumSamplers(count);
    P.samplerBank = 0;
    for (let i = 1; i <= 64; i++) {
        values["[Sampler" + i + "],track_loaded"] = 0;
        values["[Sampler" + i + "],play"] = 0;
    }
    for (let d = 0; d < 4; d++) {
        send(0x90 + d, SAMPLER_MODE_BUTTON, 0x7F);
    }
};
resetSamplers(24);
values["[Sampler1],track_loaded"] = 1;
values["[Sampler17],track_loaded"] = 1;
shiftPageRight(0);
n = sets.length;
samplerPad(0, 0);
check("sampler: 24 samplers give one bank (floor): one SHIFT + PAGE right keeps deck 1 pad 1 on [Sampler1]",
        samplerPlayed(n, 1) && !samplerPlayed(n, 17) && bankOf() === 0);
resetSamplers(8);
values["[Sampler9],track_loaded"] = 1;
send(0x91, SAMPLER_MODE_BUTTON, 0x7F);
check("sampler: 8 samplers, a right-deck pad LED is off although [Sampler9] is loaded", lastPadLed(1, 0) === false);
resetSamplers(64);
values["[Sampler18],track_loaded"] = 1;
send(0x90, 0x1B, 0x7F); // deck 1 goes to HOT CUE mode
shiftPageRight(1);
send(0x90, SAMPLER_MODE_BUTTON, 0x7F);
check("sampler: a bank change made in another pad mode shows when the deck enters sampler mode",
        lastPadLed(0, 1) === true && lastPadLed(0, 0) === false);
n = sets.length;
samplerPad(0, 1);
check("sampler: deck 1 pad 2 is [Sampler18] on bank 1", samplerPlayed(n, 18));
values["[Sampler1],track_loaded"] = 1;
setNumSamplers(16);
n = sets.length;
samplerPad(0, 0);
check("sampler: bank 1 of 64 samplers, then 16 samplers: deck 1 pad 1 is [Sampler1]", samplerPlayed(n, 1));
resetSamplers(16);
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// sampler_pad is momentary: the release always reaches the slot that the
// press pushed, also after a bank change, a pad mode change or a side change.
{
    const pressAt = (deck, pad) => { const from = sets.length; samplerPad(deck, pad); return from; };
    const releaseAt = (deck, pad) => { const from = sets.length; samplerPadUp(deck, pad); return from; };
    resetSamplers(64);
    send(0x90, SAMPLER_MODE_BUTTON, 0x7F); // the left side shows deck 1 again
    values["[Sampler1],track_loaded"] = 1;
    values["[Sampler17],track_loaded"] = 1;
    n = pressAt(0, 0);
    check("sampler_pad: plain pad on a loaded slot -> sampler_pad 1, no cue_gotoandplay",
            did(n, "[Sampler1]", "sampler_pad", 1) && !did(n, "[Sampler1]", "cue_gotoandplay"));
    shiftPageRight(0);
    n = releaseAt(0, 0);
    check("sampler_pad: bank change while held -> the release goes to [Sampler1]",
            did(n, "[Sampler1]", "sampler_pad", 0) && !did(n, "[Sampler17]", "sampler_pad"));
    n = releaseAt(0, 0);
    check("sampler_pad: a second release sends nothing", setsSince(n).length === 0);
    shiftPageLeft(0);
    pressAt(0, 0);
    n = sets.length;
    send(0x90, 0x1B, 0x7F); // HOT CUE mode while the pad is held
    check("sampler_pad: pad mode change while held -> sampler_pad 0", did(n, "[Sampler1]", "sampler_pad", 0));
    send(0x90, SAMPLER_MODE_BUTTON, 0x7F);
    pressAt(0, 0);
    n = sets.length;
    send(0x92, 0x0B, 0x7F); // deck 3 takes the left side while the pad is held
    check("sampler_pad: side change while held -> sampler_pad 0", did(n, "[Sampler1]", "sampler_pad", 0));
    send(0x90, 0x0B, 0x7F); // back to deck 1
    send(0x90, SAMPLER_MODE_BUTTON, 0x7F);
    n = pressAt(0, 1);
    samplerPadUp(0, 1);
    check("sampler_pad: an empty slot: press and release send nothing", setsSince(n).length === 0);
    n = sets.length;
    samplerPad(0, 1, true);
    check("sampler_pad: SHIFT + pad on an empty slot still loads the selected track",
            did(n, "[Sampler2]", "LoadSelectedTrack", 1) && !did(n, "[Sampler2]", "sampler_pad"));
    values["[Sampler1],play"] = 1;
    n = sets.length;
    samplerPad(0, 0, true);
    check("sampler_pad: SHIFT + pad on a playing slot still stops it", did(n, "[Sampler1]", "cue_gotoandstop", 1) && !did(n, "[Sampler1]", "sampler_pad"));
    values["[Sampler1],play"] = 0;
    resetSamplers(16);
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Grid jog. GRID SLIDE (note 0x0A) and GRID ADJUST (note 0x79) are held on
// the deck; the jog is CC 0x22 (top), 0x21 (side), SHIFT CC 0x1F and 0x26.
const jogCC = (cc, ticks) => send(0xB0, cc, 0x40 + ticks);
const gridSets = from => setsSince(from).filter(x => x[1].indexOf("beats_") === 0);
send(0x90, 0x0A, 0x7F); // GRID SLIDE held
n = sets.length;
jogCC(0x22, 10);
check("grid slide + jog +10 sets beats_translate_ms +0.5", did(n, "[Channel1]", "beats_translate_ms") && near(values["[Channel1],beats_translate_ms"], 0.5));
jogCC(0x22, -10);
check("grid slide + jog -10 sets beats_translate_ms -0.5", near(values["[Channel1],beats_translate_ms"], -0.5));
jogCC(0x21, 4);
check("grid slide + side jog slides the grid too", near(values["[Channel1],beats_translate_ms"], 0.2));
n = sets.length;
jogCC(0x22, 10);
jogCC(0x23, 10);
check("grid slide + jog does not bend or scratch the deck",
        !did(n, "[Channel1]", "platter_turn") && !did(n, "[Channel1]", "platter_touch", 1));
check("grid slide + jog sets no grid tempo step", !did(n, "[Channel1]", "beats_adjust_faster") && !did(n, "[Channel1]", "beats_adjust_slower"));
send(0x90, 0x0A, 0x00);

send(0x90, 0x79, 0x7F); // GRID ADJUST held
n = sets.length;
jogCC(0x22, P.gridAdjustTicks);
check("grid adjust + " + P.gridAdjustTicks + " ticks forward sets one beats_adjust_faster",
        setsSince(n).filter(x => x[0] === "[Channel1]" && x[1] === "beats_adjust_faster").length === 1 && !did(n, "[Channel1]", "beats_adjust_slower"));
n = sets.length;
jogCC(0x22, -P.gridAdjustTicks);
check("grid adjust + " + P.gridAdjustTicks + " ticks back sets one beats_adjust_slower",
        setsSince(n).filter(x => x[1] === "beats_adjust_slower").length === 1 && !did(n, "[Channel1]", "beats_adjust_faster"));
send(0x90, 0x79, 0x00);
send(0x90, 0x79, 0x7F);
n = sets.length;
jogCC(0x22, P.gridAdjustTicks - 1);
check("grid adjust + fewer ticks than a step sets no grid control", gridSets(n).length === 0);
n = sets.length;
jogCC(0x22, 1);
check("grid adjust: the ticks add up to one step", setsSince(n).filter(x => x[1] === "beats_adjust_faster").length === 1);
n = sets.length;
jogCC(0x22, 3);
check("grid adjust + jog does not bend or scratch the deck", !did(n, "[Channel1]", "platter_turn") && !did(n, "[Channel1]", "platter_touch", 1));
check("grid adjust + jog does not slide the grid", !did(n, "[Channel1]", "beats_translate_ms"));
send(0x90, 0x79, 0x00);

n = sets.length;
jogCC(0x22, 20);
jogCC(0x21, 20);
check("no grid button held: a jog turn sets no grid control", gridSets(n).length === 0);
check("no grid button held: a jog turn goes to the platter", did(n, "[Channel1]", "platter_turn"));
n = sets.length;
jogCC(0x1F, 10);
check("SHIFT + top jog slides the grid", did(n, "[Channel1]", "beats_translate_ms") && near(values["[Channel1],beats_translate_ms"], 0.5));
n = sets.length;
jogCC(0x26, -10);
check("SHIFT + side jog slides the grid", near(values["[Channel1],beats_translate_ms"], -0.5));
check("SHIFT + jog does not bend or scratch the deck (side)", !did(n, "[Channel1]", "platter_turn") && !did(n, "[Channel1]", "platter_touch", 1));
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// TEMPO slider: rate_physical is the exact slider position; rate follows
// rekordbox's steps (0.02 % at 6 %, 0.04 % at 10 % and 16 %, 0.5 % at WIDE).
const tempoAt = (raw, range) => {
    values["[Channel1],rateRange"] = range;
    send(0xB0, 0x00, raw >> 7);
    send(0xB0, 0x20, raw & 0x7F);
    return values["[Channel1],rate"];
};
const position = raw => 1 - 2 * (raw / 0x3FFF);
const onStep = (rate, range, step) => {
    const x = rate * range * 100 / step;
    return Math.abs(x - Math.round(x)) < 1e-6;
};
let rate = tempoAt(6507, 0.06);
check("tempo: rate_physical is the exact slider position", values["[Channel1],rate_physical"] === position(6507));
check("tempo: range 6 %, +1.234 % rounds to +1.24 %", Math.abs(rate - 1.24 / 6) < 1e-9);
rate = tempoAt(6507, 0.10);
check("tempo: range 10 % gives a multiple of 0.04 %", onStep(rate, 0.10, 0.04) && values["[Channel1],rate_physical"] === position(6507));
check("tempo: range 10 %, +2.056 % rounds to +2.04 %", Math.abs(rate - 2.04 / 10) < 1e-9);
rate = tempoAt(3001, 0.16);
check("tempo: range 16 % gives a multiple of 0.04 %", onStep(rate, 0.16, 0.04) && rate !== position(3001));
rate = tempoAt(3001, 1.0);
check("tempo: WIDE gives a multiple of 0.5 %", onStep(rate, 1.0, 0.5) && rate !== position(3001));
for (const range of [0.06, 0.10, 0.16, 1.0]) {
    check("tempo: range " + range + ", centre gives rate 0", tempoAt(8192, range) === 0 && Object.is(values["[Channel1],rate"], 0));
}
// The ends are exact for every range, also when the end is not a multiple of the step.
for (const range of [0.06, 0.10, 0.1101, 0.16, 0.372, 1.0]) {
    check("tempo: range " + range + ", the slider ends give rate -1 and +1",
            tempoAt(0x3FFF, range) === -1 && tempoAt(0, range) === 1);
}
rate = tempoAt(6507, 0);
check("tempo: rateRange 0 writes the unrounded value", rate === position(6507));
values["[Channel1],rateRange"] = "x";
send(0xB0, 0x00, 6507 >> 7);
send(0xB0, 0x20, 6507 & 0x7F);
check("tempo: rateRange not a number writes the unrounded value", values["[Channel1],rate"] === position(6507));
values["[Channel1],rateRange"] = 0;
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Instant Double: the second LOAD copies the deck that the other side controls.
const ctxDate = vm.runInContext("Date", ctx);
const realDateNow = ctxDate.now;
let fakeNow = 1000000;
ctxDate.now = () => fakeNow;
function loadTwice(deckIndex, gap, leftAlt, rightAlt) {
    values["[Skin],left_deck_alt"] = leftAlt;
    values["[Skin],right_deck_alt"] = rightAlt;
    fakeNow += 10000;
    const from = sets.length;
    send(0x96, 0x46 + deckIndex, 0x7F);
    send(0x96, 0x46 + deckIndex, 0x00);
    fakeNow += gap;
    send(0x96, 0x46 + deckIndex, 0x7F);
    send(0x96, 0x46 + deckIndex, 0x00);
    values["[Skin],left_deck_alt"] = 0;
    values["[Skin],right_deck_alt"] = 0;
    return from;
}
const cloneOf = (from, group) => setsSince(from).filter(s => s[0] === group && s[1] === "CloneFromDeck").map(s => s[2]);
n = loadTwice(0, 100, 0, 0);
check("instant double: sides 0/0, LOAD on deck 1 -> CloneFromDeck 2", JSON.stringify(cloneOf(n, "[Channel1]")) === "[2]");
n = loadTwice(1, 100, 0, 0);
check("instant double: sides 0/0, LOAD on deck 2 -> CloneFromDeck 1", JSON.stringify(cloneOf(n, "[Channel2]")) === "[1]");
n = loadTwice(0, 100, 0, 1);
check("instant double: right side shows deck 4, LOAD on deck 1 -> CloneFromDeck 4", JSON.stringify(cloneOf(n, "[Channel1]")) === "[4]");
n = loadTwice(1, 100, 1, 0);
check("instant double: left side shows deck 3, LOAD on deck 2 -> CloneFromDeck 3", JSON.stringify(cloneOf(n, "[Channel2]")) === "[3]");
n = loadTwice(2, 100, 1, 0);
check("instant double: right side shows deck 2, LOAD on deck 3 -> CloneFromDeck 2", JSON.stringify(cloneOf(n, "[Channel3]")) === "[2]");
n = loadTwice(3, 100, 1, 1);
check("instant double: left side shows deck 3, LOAD on deck 4 -> CloneFromDeck 3", JSON.stringify(cloneOf(n, "[Channel4]")) === "[3]");
n = loadTwice(2, 100, 1, 1);
check("instant double: right side shows deck 4, LOAD on deck 3 -> CloneFromDeck 4", JSON.stringify(cloneOf(n, "[Channel3]")) === "[4]");
n = loadTwice(0, 100, 0, 0);
check("instant double: first push loads the selected track", did(n, "[Channel1]", "LoadSelectedTrack", 1));
n = sets.length;
fakeNow += 10000;
send(0x96, 0x46, 0x7F);
send(0x96, 0x46, 0x00);
check("single LOAD sends LoadSelectedTrack and no CloneFromDeck", did(n, "[Channel1]", "LoadSelectedTrack", 1) && !did(n, "[Channel1]", "CloneFromDeck"));
n = loadTwice(0, 5000, 0, 1);
check("two LOAD pushes outside the window send no CloneFromDeck", !did(n, "[Channel1]", "CloneFromDeck"));
{
    const savedDecks = P.numDecks;
    P.numDecks = 2;
    n = loadTwice(0, 100, 0, 1);
    P.numDecks = savedDecks;
    check("instant double: deck 4 does not exist -> falls back to deck 2", JSON.stringify(cloneOf(n, "[Channel1]")) === "[2]");
}
ctxDate.now = realDateNow;
check("instant double checks leave both sides at 0", values["[Skin],left_deck_alt"] === 0 && values["[Skin],right_deck_alt"] === 0);
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Fader start (manual p.62-63): "back" sets the cue on a paused deck and
// goes back to the cue point and stops on a playing deck.
{
    const reset = () => { for (let d = 1; d <= 4; d++) { values["[Channel" + d + "],play"] = 0; values["[Channel" + d + "],orientation"] = 1; } };
    reset();
    let m = sets.length;
    send(0x91, 0x52, 0x7F);
    check("fader start: channel fader back on a paused deck -> cue_set", did(m, "[Channel2]", "cue_set", 1) && !did(m, "[Channel2]", "cue_gotoandstop"));
    values["[Channel2],play"] = 1;
    m = sets.length;
    send(0x91, 0x52, 0x7F);
    check("fader start: channel fader back on a playing deck -> cue_gotoandstop", did(m, "[Channel2]", "cue_gotoandstop", 1) && !did(m, "[Channel2]", "cue_set"));
    values["[Channel2],play"] = 0;
    m = sets.length;
    send(0x91, 0x66, 0x7F);
    check("fader start: channel fader start still sets play", did(m, "[Channel2]", "play", 1));

    // AI-generated (Claude Code). Start of AI-generated text.
    // With 3 or 4 decks the crossfader start acts only on the deck that its
    // side of the controller shows, not on the hidden partner (1/3, 2/4).
    const sides = (left, right) => { values["[Skin],left_deck_alt"] = left; values["[Skin],right_deck_alt"] = right; };
    const untouched = (from, groups) => groups.every(g => !did(from, g, "cue_set") && !did(from, g, "cue_gotoandstop") && !did(from, g, "play"));
    reset();
    values["[Channel1],orientation"] = 0; values["[Channel3],orientation"] = 0;
    values["[Channel3],play"] = 1;
    values["[Channel2],orientation"] = 1; values["[Channel4],orientation"] = 2;
    sides(0, 0);
    m = sets.length;
    send(0x96, 0x52, 0x7F);
    check("fader start: crossfader back left, side on deck 1, paused -> cue_set", did(m, "[Channel1]", "cue_set", 1) && !did(m, "[Channel1]", "cue_gotoandstop"));
    check("fader start: crossfader back left, side on deck 1 -> deck 3 untouched", untouched(m, ["[Channel3]"]));
    sides(1, 0);
    m = sets.length;
    send(0x96, 0x52, 0x7F);
    check("fader start: crossfader back left, side on deck 3, playing -> cue_gotoandstop", did(m, "[Channel3]", "cue_gotoandstop", 1) && !did(m, "[Channel3]", "cue_set"));
    check("fader start: crossfader back left, side on deck 3 -> deck 1 untouched", untouched(m, ["[Channel1]"]));
    check("fader start: crossfader back left leaves other orientations", untouched(m, ["[Channel2]", "[Channel4]"]));

    reset();
    values["[Channel2],orientation"] = 2; values["[Channel4],orientation"] = 2;
    values["[Channel4],play"] = 1;
    values["[Channel1],orientation"] = 0; values["[Channel3],orientation"] = 1;
    sides(0, 0);
    m = sets.length;
    send(0x96, 0x53, 0x7F);
    check("fader start: crossfader back right, side on deck 2, paused -> cue_set", did(m, "[Channel2]", "cue_set", 1) && !did(m, "[Channel2]", "cue_gotoandstop"));
    check("fader start: crossfader back right, side on deck 2 -> deck 4 untouched", untouched(m, ["[Channel4]"]));
    sides(0, 1);
    m = sets.length;
    send(0x96, 0x53, 0x7F);
    check("fader start: crossfader back right, side on deck 4, playing -> cue_gotoandstop", did(m, "[Channel4]", "cue_gotoandstop", 1) && !did(m, "[Channel4]", "cue_set"));
    check("fader start: crossfader back right leaves other orientations and deck 2", untouched(m, ["[Channel1]", "[Channel2]", "[Channel3]"]));

    reset();
    values["[Channel1],orientation"] = 0; values["[Channel3],orientation"] = 0; values["[Channel2],orientation"] = 2;
    sides(0, 0);
    m = sets.length;
    send(0x96, 0x50, 0x7F);
    send(0x96, 0x51, 0x7F);
    check("fader start: crossfader start still sets play", did(m, "[Channel1]", "play", 1) && did(m, "[Channel2]", "play", 1));
    check("fader start: crossfader start left, side on deck 1 -> only [Channel1] plays", untouched(m, ["[Channel3]"]));
    sides(1, 0);
    m = sets.length;
    send(0x96, 0x50, 0x7F);
    check("fader start: crossfader start left, side on deck 3 -> only [Channel3] plays", did(m, "[Channel3]", "play", 1) && untouched(m, ["[Channel1]"]));
    // A deck of the right side set to the left crossfader side still starts
    // when its side shows it.
    reset();
    values["[Channel1],orientation"] = 0; values["[Channel2],orientation"] = 0;
    sides(0, 0);
    m = sets.length;
    send(0x96, 0x50, 0x7F);
    check("fader start: crossfader start left starts deck 2 when it is set to the left", did(m, "[Channel1]", "play", 1) && did(m, "[Channel2]", "play", 1));
    // 2 decks: the side values play no part.
    reset();
    values["[Channel1],orientation"] = 0; values["[Channel2],orientation"] = 0;
    sides(1, 1);
    const savedDecks = P.numDecks;
    P.numDecks = 2;
    m = sets.length;
    send(0x96, 0x50, 0x7F);
    P.numDecks = savedDecks;
    check("fader start: 2 decks, crossfader start ignores the side values", did(m, "[Channel1]", "play", 1) && did(m, "[Channel2]", "play", 1));
    sides(0, 0);
    reset();
    // End of AI-generated text.
}

// BEAT FX ON/OFF flashes while the effect is on (manual p.65).
{
    const fxLeds = from => leds.slice(from).filter(l => l[0] === 0x94 && l[1] === 0x47).map(l => l[2]);
    const live = () => Object.entries(timers)
        .filter(([id, tm]) => Number(id) !== P.blinkTimer && !tm.oneShot && tm.ms === P.beatFxFlashMs)
        .map(entry => entry[1]);
    check("beat fx flash: half period is 250 ms", P.beatFxFlashMs === 250);
    engine.setValue(fxSlot, "enabled", 0);
    let l = leds.length;
    engine.setValue(fxSlot, "enabled", 1);
    check("beat fx flash: effect on -> first LED message is on", fxLeds(l)[0] === P.LED_ON);
    check("beat fx flash: effect on -> one timer with beatFxFlashMs", live().length === 1);
    l = leds.length;
    live().forEach(tm => tm.cb());
    live().forEach(tm => tm.cb());
    live().forEach(tm => tm.cb());
    const ticks = fxLeds(l);
    check("beat fx flash: ticks alternate off, on, off", ticks.length === 3 && ticks[0] === P.LED_OFF && ticks[1] === P.LED_ON && ticks[2] === P.LED_OFF);
    engine.setValue(fxSlot, "enabled", 1);
    check("beat fx flash: enabled written 1 two times -> one timer", live().length === 1);
    l = leds.length;
    engine.setValue(fxSlot, "enabled", 0);
    const offLeds = fxLeds(l);
    check("beat fx flash: effect off -> timer stopped, last LED message off", live().length === 0 && offLeds[offLeds.length - 1] === P.LED_OFF);
    engine.setValue(fxSlot, "enabled", 1);
    check("beat fx flash: effect on again -> timer runs", live().length === 1);
    // shutdown is checked here and the script is not used after it.
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// SHIFT + BEAT FX ON (0x43) holds the Release FX ([ReleaseFX],hold). The
// release ends it, also when SHIFT goes up first and the release comes on the
// plain ON note (0x47). The ON light is steady while the Release FX plays.
{
    const rfx = "[ReleaseFX]";
    const onLed = () => { const m = leds.filter(x => x[0] === 0x94 && x[1] === 0x47).pop(); return m ? m[2] : null; };
    engine.setValue(fxSlot, "enabled", 1);
    n = sets.length;
    send(0x94, 0x43, 0x7F);
    check("release fx: SHIFT + ON press -> [ReleaseFX],hold 1", did(n, rfx, "hold", 1));
    check("release fx: SHIFT + ON does not write the Beat FX enabled itself", !did(n, fxSlot, "enabled"));
    n = sets.length;
    send(0x94, 0x43, 0x00);
    check("release fx: SHIFT + ON release -> hold 0", did(n, rfx, "hold", 0));
    n = sets.length;
    send(0x94, 0x43, 0x7F);
    send(0x94, 0x47, 0x00); // SHIFT went up first
    check("release fx: SHIFT up first, the release on 0x47 -> hold 0, Beat FX untouched",
            did(n, rfx, "hold", 0) && !did(n, fxSlot, "enabled"));
    n = sets.length;
    send(0x94, 0x43, 0x00);
    send(0x94, 0x47, 0x00);
    check("release fx: a second release writes nothing", setsSince(n).length === 0);
    n = sets.length;
    send(0x94, 0x47, 0x7F);
    check("release fx: a plain ON press still toggles the Beat FX", did(n, fxSlot, "enabled") && !engine.getValue(fxSlot, "enabled"));
    engine.setValue(fxSlot, "enabled", 0);
    engine.setValue(rfx, "active", 1);
    check("release fx: active with the Beat FX off -> ON light steady on", onLed() === P.LED_ON && P.beatFxFlashTimer === 0);
    engine.setValue(rfx, "active", 0);
    check("release fx: active 0 -> ON light off", onLed() === P.LED_OFF);
    engine.setValue(fxSlot, "enabled", 1);
    check("release fx: the Beat FX on still flashes", P.beatFxFlashTimer !== 0);
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Browser with the drill-in sidebar ([Library],sidebar_drillin = 1): BACK
// goes up one breadcrumb (GoBack; from the track list it goes to the
// sidebar first), SHIFT + BACK still moves the focus forward, the knob and
// its press keep MoveVertical / GoToItem. With the tree sidebar (0) BACK
// keeps MoveFocusBackward.
{
    const lib = "[Library]";
    values[key(lib, "sidebar_drillin")] = 0;
    n = sets.length;
    send(0x96, 0x65, 0x7F);
    check("tree sidebar: BACK -> MoveFocusBackward", did(n, lib, "MoveFocusBackward", 1) && !did(n, lib, "GoBack"));

    values[key(lib, "sidebar_drillin")] = 1;
    values[key(lib, "focused_widget")] = 2; // the sidebar
    n = sets.length;
    send(0x96, 0x65, 0x7F);
    check("drill-in sidebar: BACK -> GoBack", did(n, lib, "GoBack", 1) && !did(n, lib, "MoveFocusBackward"));
    n = sets.length;
    send(0x96, 0x65, 0x00);
    check("drill-in sidebar: BACK release sets nothing", setsSince(n).length === 0);
    values[key(lib, "focused_widget")] = P.FOCUS_TRACKS_TABLE;
    n = sets.length;
    send(0x96, 0x65, 0x7F);
    check("drill-in sidebar: BACK on the track list -> GoBack", did(n, lib, "GoBack", 1) && !did(n, lib, "MoveFocusBackward"));
    values[key(lib, "focused_widget")] = 2;
    n = sets.length;
    send(0x96, 0x66, 0x7F);
    check("drill-in sidebar: SHIFT + BACK -> MoveFocusForward", did(n, lib, "MoveFocusForward", 1) && !did(n, lib, "GoBack"));
    n = sets.length;
    send(0xB6, 0x40, 0x01);
    send(0xB6, 0x40, 0x7F);
    check("drill-in sidebar: knob turns -> MoveVertical +1 then -1",
        did(n, lib, "MoveVertical", P.relative(0x01)) && did(n, lib, "MoveVertical", P.relative(0x7F))
        && P.relative(0x01) === 1 && P.relative(0x7F) === -1);
    n = sets.length;
    send(0x96, 0x41, 0x7F);
    check("drill-in sidebar: BROWSE press on the sidebar -> GoToItem", did(n, lib, "GoToItem", 1) && !did(n, lib, "load_prompt_push"));
    values[key(lib, "load_prompt")] = 1;
    n = sets.length;
    send(0xB6, 0x40, 0x01);
    check("drill-in sidebar: knob with the load prompt open picks the deck", did(n, lib, "load_prompt_select") && !did(n, lib, "MoveVertical"));
    values[key(lib, "load_prompt")] = 0;
    values[key(lib, "sidebar_drillin")] = 0;
    values[key(lib, "focused_widget")] = 0;
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// LOAD with the drill-in sidebar on and the load prompt closed loads the
// selected track (the sidebar style does not change LOAD).
{
    const lib = "[Library]";
    values[key(lib, "sidebar_drillin")] = 1;
    values[key(lib, "load_prompt")] = 0;
    for (const focus of [2, P.FOCUS_TRACKS_TABLE]) {
        values[key(lib, "focused_widget")] = focus;
        // The fake clock is gone here: clear the last push so this LOAD is
        // a single push, not an instant double.
        P.decks[0].lastLoadPress = 0;
        n = sets.length;
        send(0x96, 0x46, 0x7F);
        send(0x96, 0x46, 0x00);
        check("drill-in sidebar: LOAD (focus " + focus + ") -> LoadSelectedTrack on [Channel1]",
            did(n, "[Channel1]", "LoadSelectedTrack", 1) && !did(n, lib, "load_prompt_load")
            && !did(n, "[Channel1]", "CloneFromDeck"));
    }
    values[key(lib, "sidebar_drillin")] = 0;
    values[key(lib, "focused_widget")] = 0;
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// SLIP LED (manual p.58): lit while slip is on, flashing while the track
// plays on in the background (loop or roll, reverse, scratch).
{
    const g = "[Channel1]";
    const slipLeds = from => leds.slice(from).filter(m => m[0] === 0x90 && m[1] === 0x40).map(m => m[2]);
    const lastSlip = () => { const a = slipLeds(0); return a[a.length - 1]; };
    const slipBlinks = () => !!(P.blinkingLeds || {})[0x90 * 0x80 + 0x40];
    for (const k of ["loop_enabled", "reverseroll", "reverse", "slip_enabled"]) {
        engine.setValue(g, k, 0);
    }
    P.decks[0].vinylMode = true;
    check("blink timer: none when nothing flashes", P.blinkCount === 0 && P.blinkTimer === 0);
    engine.setValue(g, "slip_enabled", 1);
    check("slip LED: steady with slip on and no loop", lastSlip() === P.LED_ON && !slipBlinks());
    engine.setValue(g, "loop_enabled", 1);
    check("slip LED: flashes in a loop with slip on",
            slipBlinks() && lastSlip() === P.LED_ON && !!timers[P.blinkTimer] && timers[P.blinkTimer].ms === P.blinkMs);
    const l = leds.length;
    if (timers[P.blinkTimer]) {
        timers[P.blinkTimer].cb();
        timers[P.blinkTimer].cb();
    }
    check("slip LED: the blink timer sends off, then on", JSON.stringify(slipLeds(l)) === JSON.stringify([P.LED_OFF, P.LED_ON]));
    engine.setValue(g, "loop_enabled", 0);
    check("slip LED: steady again when the loop ends", lastSlip() === P.LED_ON && !slipBlinks());
    check("blink timer: stopped when nothing flashes", P.blinkTimer === 0 && P.blinkCount === 0);
    engine.setValue(g, "reverseroll", 1);
    check("slip LED: flashes in reverse roll", slipBlinks());
    engine.setValue(g, "reverseroll", 0);
    engine.setValue(g, "reverse", 1);
    check("slip LED: flashes in reverse", slipBlinks());
    engine.setValue(g, "reverse", 0);
    send(0x90, 0x36, 0x7F);
    check("slip LED: flashes while the jog is touched in vinyl mode", slipBlinks());
    send(0x90, 0x36, 0x00);
    check("slip LED: steady after the jog is released", !slipBlinks() && lastSlip() === P.LED_ON);
    P.decks[0].vinylMode = false;
    send(0x90, 0x36, 0x7F);
    check("slip LED: a jog touch in CDJ mode does not flash", !slipBlinks());
    send(0x90, 0x36, 0x00);
    P.decks[0].vinylMode = true;
    engine.setValue(g, "loop_enabled", 1);
    engine.setValue(g, "slip_enabled", 0);
    check("slip LED: off with slip off, also in a loop", lastSlip() === P.LED_OFF && !slipBlinks() && P.blinkTimer === 0);
    const state = leds.filter(m => m[0] === 0x9F && m[1] === 0x24).pop();
    check("slip: the slip state note 9F 24 still follows slip_enabled", !!state && state[2] === P.LED_OFF);
    engine.setValue(g, "loop_enabled", 0);
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Sampler pad LEDs (Mix Two's choice; rekordbox is not known): an empty slot
// is off, a loaded slot is lit, a playing slot flashes.
{
    const padId = (deck, pad) => (0x97 + deck * 2) * 0x80 + 0x30 + pad;
    const blinks = (deck, pad) => !!(P.blinkingLeds || {})[padId(deck, pad)];
    const lastLed = (deck, pad) => {
        const m = leds.filter(x => x[0] === 0x97 + deck * 2 && x[1] === 0x30 + pad).pop();
        return m ? m[2] : null;
    };
    resetSamplers(16);
    check("sampler pad: off when empty", lastLed(1, 0) === P.LED_OFF && !blinks(1, 0));
    engine.setValue("[Sampler9]", "track_loaded", 1);
    check("sampler pad: lit when loaded", lastLed(1, 0) === P.LED_ON && !blinks(1, 0));
    engine.setValue("[Sampler9]", "play", 1);
    check("sampler pad: flashes while playing", blinks(1, 0) && !!timers[P.blinkTimer]);
    check("sampler pad: the right decks flash slot 9, the left decks do not", blinks(3, 0) && !blinks(0, 0) && !blinks(2, 0));
    const l = leds.length;
    if (timers[P.blinkTimer]) {
        timers[P.blinkTimer].cb();
    }
    check("sampler pad: the blink timer turns the playing pad off for a moment",
            leds.slice(l).some(m => m[0] === 0x99 && m[1] === 0x30 && m[2] === P.LED_OFF));
    engine.setValue("[Sampler9]", "play", 0);
    check("sampler pad: steady after stop", lastLed(1, 0) === P.LED_ON && !blinks(1, 0));
    check("sampler pad: no flash, no blink timer", P.blinkTimer === 0);
    engine.setValue("[Sampler9]", "play", 1);
    send(0x91, 0x1B, 0x7F); // deck 2 to HOT CUE mode
    check("sampler pad: leaving sampler mode stops the flash of that deck", !blinks(1, 0) && blinks(3, 0));
    send(0x93, 0x1B, 0x7F);
    check("sampler pad: no deck in sampler mode -> no blink timer", P.blinkTimer === 0);
    engine.setValue("[Sampler9]", "play", 0);
    resetSamplers(16);
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Pad LEDs for both PAGE notes: outside hot cue mode the script folds page 2
// (pad note + 8) onto pads 1-8, so the LED goes to both notes.
{
    const on = (from, status, midino) => {
        const m = leds.slice(from).filter(x => x[0] === status && x[1] === midino).pop();
        return !!m && m[2] === P.LED_ON;
    };
    const both = (from, midino) => [0x97, 0x98].every(st => on(from, st, midino) && on(from, st, midino + 8));
    values["[Channel1],beatloop_size"] = 0;
    values["[Channel1],loop_enabled"] = 0;
    send(0x90, 0x6D, 0x7F); // deck 1 to BEAT LOOP mode
    let l = leds.length;
    engine.setValue("[Channel1]", "beatloop_size", P.beatLoopSizes[4] * P.decks[0].beatLoopScale);
    engine.setValue("[Channel1]", "loop_enabled", 1);
    check("pad LEDs: beat loop pad 5 on notes 0x64 and 0x6C", both(l, 0x64));
    check("pad LEDs: beat loop pad 1 off on notes 0x60 and 0x68",
            leds.slice(l).some(x => x[0] === 0x97 && x[1] === 0x68 && x[2] === P.LED_OFF));
    engine.setValue("[Channel1]", "loop_enabled", 0);
    send(0x90, 0x1E, 0x7F); // deck 1 to PAD FX1 mode
    l = leds.length;
    engine.setValue("[PadFX_[Channel1]]", "pad3_active", 1);
    check("pad LEDs: Pad FX pad 3 active -> notes 0x12 and 0x1A on", both(l, 0x12));
    l = leds.length;
    engine.setValue("[PadFX_[Channel1]]", "pad3_active", 0);
    check("pad LEDs: Pad FX pad 3 not active -> notes 0x12 and 0x1A off",
            [0x12, 0x1A].every(no => leds.slice(l).some(x => x[0] === 0x97 && x[1] === no && x[2] === P.LED_OFF)));
    l = leds.length;
    send(0x90, 0x20, 0x7F); // deck 1 to BEAT JUMP mode
    const jumpNotes = [];
    for (let no = 0x20; no <= 0x2F; no++) {
        jumpNotes.push(no);
    }
    check("pad LEDs: beat jump lights all 16 notes 0x20-0x2F", jumpNotes.every(no => on(l, 0x97, no)));
    l = leds.length;
    send(0x90, 0x1B, 0x7F); // deck 1 to HOT CUE mode
    check("pad LEDs: hot cue mode sends only notes 0x00-0x0F",
            leds.slice(l).filter(x => x[0] === 0x97 || x[0] === 0x98).every(x => x[1] <= 0x0F)
            && leds.slice(l).some(x => x[0] === 0x97 && x[1] === 0x0F));
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// SHIFT + headphones CUE taps the tempo of the deck (manual p.29). It must
// not change the BPM of the track (bpm_tap).
{
    n = sets.length;
    send(0x90, 0x68, 0x7F);
    send(0x90, 0x68, 0x00);
    check("SHIFT + CUE (0x68) -> tempo_tap 1 then 0",
            did(n, "[Channel1]", "tempo_tap", 1) && values["[Channel1],tempo_tap"] === 0);
    check("SHIFT + CUE never writes bpm_tap", !did(n, "[Channel1]", "bpm_tap"));
    n = sets.length;
    send(0x91, 0x68, 0x7F);
    check("SHIFT + CUE on deck 2 -> [Channel2] tempo_tap", did(n, "[Channel2]", "tempo_tap", 1) && !did(n, "[Channel1]", "tempo_tap"));
    send(0x91, 0x68, 0x00);
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// A BEAT JUMP pad writes its size to beatjump_size first (the size that the
// screen shows), then jumps. No write when the size is the same.
{
    const g = "[Channel1]";
    send(0x90, 0x20, 0x7F); // deck 1 to BEAT JUMP mode
    P.decks[0].beatJumpScale = 1;
    values[g + ",beatjump_size"] = 4;
    n = sets.length;
    send(0x97, 0x22, 0x7F); // pad 3: 2 beats to the left
    send(0x97, 0x22, 0x00);
    const since = setsSince(n).filter(s => s[0] === g);
    const sizeAt = since.findIndex(s => s[1] === "beatjump_size" && s[2] === 2);
    const jumpAt = since.findIndex(s => s[1] === "beatjump" && s[2] === -2);
    check("beat jump pad 3 -> beatjump_size 2, then beatjump -2", sizeAt >= 0 && jumpAt > sizeAt);
    n = sets.length;
    send(0x97, 0x23, 0x7F); // pad 4: 2 beats to the right
    check("beat jump pad 4 -> beatjump +2, no beatjump_size write when the size is the same",
            did(n, g, "beatjump", 2) && !did(n, g, "beatjump_size"));
    send(0x97, 0x23, 0x00);
    send(0x90, 0x2E, 0x7F); // PAGE right in BEAT JUMP mode: sizes x2
    n = sets.length;
    send(0x97, 0x27, 0x7F); // pad 8: 16 beats to the right
    check("beat jump: after PAGE right, pad 8 -> beatjump_size 16 and beatjump +16",
            did(n, g, "beatjump_size", 16) && did(n, g, "beatjump", 16));
    send(0x97, 0x27, 0x00);
    n = sets.length;
    send(0x97, 0x27, 0x00);
    check("beat jump: pad release writes nothing", setsSince(n).length === 0);
    P.decks[0].beatJumpScale = 1;
    send(0x90, 0x1B, 0x7F); // deck 1 back to HOT CUE mode
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Mixer Mode message 9F 46 00: stops the deck's copy of the TRIM and EQ
// messages of channels 1 / 2 onto channels 3 / 4. Sent one time when there
// are 3 or more decks, at init or when num_decks changes. 7F is never sent.
{
    const modeMsgs = from => leds.slice(from).filter(m => m[0] === 0x9F && m[1] === 0x46);
    check("mixer mode: 9F 46 is only ever sent with value 00", modeMsgs(0).length > 0 && modeMsgs(0).every(m => m[2] === 0x00));
    let l = leds.length;
    values["[App],num_decks"] = 4;
    for (const k of Object.keys(handlers)) delete handlers[k];
    P.init("DDJ-800", false);
    check("mixer mode: init with 4 decks sends 9F 46 00 one time", modeMsgs(l).length === 1 && modeMsgs(l)[0][2] === 0x00);
    l = leds.length;
    values["[App],num_decks"] = 2;
    for (const k of Object.keys(handlers)) delete handlers[k];
    P.init("DDJ-800", false);
    check("mixer mode: init with 2 decks sends no 9F 46", modeMsgs(l).length === 0);
    l = leds.length;
    engine.setValue("[App]", "num_decks", 4);
    check("mixer mode: num_decks 2 -> 4 sends 9F 46 00 one time", modeMsgs(l).length === 1 && modeMsgs(l)[0][2] === 0x00);
    l = leds.length;
    engine.setValue("[App]", "num_decks", 2);
    engine.setValue("[App]", "num_decks", 4);
    check("mixer mode: later changes of num_decks send it no more", modeMsgs(l).length === 0);
    check("mixer mode: 9F 46 7F is never sent", !leds.some(m => m[0] === 0x9F && m[1] === 0x46 && m[2] !== 0x00));
    const modeAt = leds.findIndex(m => m[0] === 0x9F && m[1] === 0x46);
    check("mixer mode: the message is not an LED (shutdown does not send it again)", !P.usedLeds[0x9F * 0x80 + 0x46] && modeAt >= 0);
    values["[App],num_decks"] = 4;
    for (const k of Object.keys(handlers)) delete handlers[k];
    P.init("DDJ-800", false);
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// A jog release always ends a scratch that the script started, also while
// GRID ADJUST, GRID SLIDE or a loop point adjust is on. A touch in those
// states does not start a scratch.
{
    const g = "[Channel1]";
    const realEnable = engine.scratchEnable, realDisable = engine.scratchDisable;
    let scratchOn = false;
    engine.scratchEnable = () => { scratchOn = true; };
    engine.scratchDisable = () => { scratchOn = false; };
    const held = [
        ["GRID ADJUST", () => send(0x90, 0x79, 0x7F), () => send(0x90, 0x79, 0x00)],
        ["GRID SLIDE", () => send(0x90, 0x0A, 0x7F), () => send(0x90, 0x0A, 0x00)],
        ["loop in adjust", () => { P.decks[0].loopAdjustIn = true; }, () => { P.decks[0].loopAdjustIn = false; }],
        ["loop out adjust", () => { P.decks[0].loopAdjustOut = true; }, () => { P.decks[0].loopAdjustOut = false; }],
    ];
    P.decks[0].vinylMode = true;
    for (const algorithm of [1, 0]) {
        values["[App],scratch_algorithm"] = algorithm;
        const label = algorithm === 1 ? "platter: " : "Mixxx scratch: ";
        const scratching = () => (algorithm === 1 ? values[g + ",platter_touch"] === 1 : scratchOn);
        for (const [name, on, off] of held) {
            send(0x90, 0x36, 0x7F);
            const started = scratching();
            on();
            send(0x90, 0x36, 0x00);
            check(label + "touch, " + name + " on, release -> the scratch ends",
                    started && !scratching() && values[g + ",platter_touch"] === 0 && !P.decks[0].scratching);
            send(0x90, 0x36, 0x7F);
            check(label + "a touch while " + name + " is on starts no scratch", !scratching() && !P.decks[0].scratching);
            send(0x90, 0x36, 0x00);
            off();
        }
    }
    // The SLIP LED follows: it flashes while scratching and is steady after
    // the release, also when GRID ADJUST went on during the touch.
    values["[App],scratch_algorithm"] = 1;
    engine.setValue(g, "slip_enabled", 1);
    send(0x90, 0x36, 0x7F);
    const flashing = !!P.blinkingLeds[0x90 * 0x80 + 0x40];
    send(0x90, 0x79, 0x7F);
    send(0x90, 0x36, 0x00);
    check("slip LED: touch, GRID ADJUST on, release -> steady again",
            flashing && !P.blinkingLeds[0x90 * 0x80 + 0x40] && P.blinkTimer === 0);
    send(0x90, 0x79, 0x00);
    engine.setValue(g, "slip_enabled", 0);
    values["[App],scratch_algorithm"] = 0;
    engine.scratchEnable = realEnable;
    engine.scratchDisable = realDisable;
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// PAD FX 1 / 2: bank 1 / 2 of [PadFX_[ChannelN]]; PAGE < > set page 1 / 2; a
// pad pushes padK while held; the lights follow padK_active. BEAT < > while
// a pad is held step the pad's beat, not the Beat FX.
{
    const fx = "[PadFX_[Channel1]]";
    const lastLed = (status, midino) => { const m = leds.filter(x => x[0] === status && x[1] === midino).pop(); return m ? m[2] : null; };
    send(0x90, 0x1B, 0x7F); // start in HOT CUE mode
    values[fx + ",bank"] = 2; // as after SHIFT + PAD FX1 before
    n = sets.length;
    send(0x90, 0x1E, 0x7F); // PAD FX1
    check("pad fx: PAD FX1 -> bank 1", values[fx + ",bank"] === 1 && did(n, fx, "bank", 1));
    send(0x90, 0x2D, 0x7F); // PAGE right in PAD FX1 mode
    check("pad fx: PAGE right -> page 2", values[fx + ",page"] === 2);
    send(0x90, 0x25, 0x7F); // PAGE left
    check("pad fx: PAGE left -> page 1", values[fx + ",page"] === 1);
    n = sets.length;
    send(0x97, 0x12, 0x7F);
    check("pad fx: pad 3 press -> pad3 1", did(n, fx, "pad3", 1));
    check("pad fx: no roll and no effect unit 2 / 3 any more",
            !setsSince(n).some(s => s[1].indexOf("beatlooproll_") === 0 || s[0].indexOf("[EffectRack1_EffectUnit2") === 0 || s[0].indexOf("[EffectRack1_EffectUnit3") === 0));
    n = sets.length;
    send(0x94, 0x4B, 0x7F);
    send(0x94, 0x4B, 0x00);
    check("pad fx: BEAT > while a pad is held -> beat_up 1 then 0, Beat FX beat untouched",
            did(n, fx, "beat_up", 1) && values[fx + ",beat_up"] === 0 && !did(n, fxSlot, "parameter1"));
    n = sets.length;
    send(0x94, 0x4A, 0x7F);
    check("pad fx: BEAT < while a pad is held -> beat_down", did(n, fx, "beat_down", 1) && !did(n, fxSlot, "parameter1"));
    n = sets.length;
    send(0x97, 0x12, 0x00);
    check("pad fx: pad 3 release -> pad3 0", did(n, fx, "pad3", 0));
    n = sets.length;
    send(0x94, 0x4B, 0x7F);
    check("pad fx: BEAT > with no pad held steps the Beat FX again", did(n, fxSlot, "parameter1") && !did(n, fx, "beat_up"));
    n = sets.length;
    send(0x97, 0x1A, 0x7F); // page 2 note of pad 3
    send(0x97, 0x1A, 0x00);
    check("pad fx: the page 2 note of pad 3 -> pad3 press and release", did(n, fx, "pad3", 1) && did(n, fx, "pad3", 0));
    // A held pad always gets its release.
    send(0x97, 0x10, 0x7F);
    n = sets.length;
    send(0x90, 0x2D, 0x7F); // PAGE right while pad 1 is held
    send(0x97, 0x10, 0x00);
    check("pad fx: page change while held -> the release goes to pad1", did(n, fx, "page", 2) && did(n, fx, "pad1", 0));
    send(0x97, 0x10, 0x7F);
    n = sets.length;
    send(0x90, 0x1B, 0x7F); // HOT CUE while pad 1 is held
    check("pad fx: pad mode change while held -> pad1 0", did(n, fx, "pad1", 0));
    send(0x90, 0x1E, 0x7F);
    send(0x97, 0x10, 0x7F);
    n = sets.length;
    send(0x92, 0x0B, 0x7F); // deck 3 takes the left side
    check("pad fx: side change while held -> pad1 0", did(n, fx, "pad1", 0));
    send(0x90, 0x0B, 0x7F);
    send(0x90, 0x1E, 0x7F);
    // Bank 2: SHIFT + PAD FX1 (pad mode notes 0x50-0x57).
    n = sets.length;
    send(0x90, 0x6B, 0x7F);
    check("pad fx: SHIFT + PAD FX1 -> bank 2", did(n, fx, "bank", 2));
    n = sets.length;
    send(0x97, 0x52, 0x7F);
    check("pad fx: bank 2 pad 3 press -> pad3 1", did(n, fx, "pad3", 1));
    send(0x97, 0x52, 0x00);
    send(0x90, 0x31, 0x7F); // PAGE right in PAD FX2 mode
    check("pad fx: PAGE right in bank 2 -> page 2", values[fx + ",page"] === 2);
    engine.setValue(fx, "pad3_active", 1);
    check("pad fx: bank 2 pad 3 active -> LED 0x52 on", lastLed(0x97, 0x52) === P.LED_ON);
    engine.setValue(fx, "pad3_active", 0);
    n = sets.length;
    send(0x99, 0x10, 0x7F); // deck 2 pad 1
    check("pad fx: deck 2 pad 1 -> [PadFX_[Channel2]] pad1", did(n, "[PadFX_[Channel2]]", "pad1", 1) && !did(n, fx, "pad1"));
    send(0x99, 0x10, 0x00);
    send(0x90, 0x1B, 0x7F);
    send(0x91, 0x1B, 0x7F);
}
// End of AI-generated text.

// Every bound handler runs without throwing (press and release).
let thrown = 0;
for (const k of Object.keys(handlers)) {
    const status = Math.floor(k / 0x80), midino = k % 0x80;
    for (const v of [0x7F, 0x00, 0x41, 0x3F]) {
        try { send(status, midino, v); } catch (e) { thrown++; if (thrown < 5) console.log("  threw", status.toString(16), midino.toString(16), e.message); }
    }
}
check("no handler throws (" + Object.keys(handlers).length + " bindings)", thrown === 0);
engine.setValue(fxSlot, "enabled", 0);
engine.setValue(fxSlot, "enabled", 1);
const flashLive = () => Object.entries(timers)
    .filter(([id, tm]) => Number(id) !== P.blinkTimer && !tm.oneShot && tm.ms === P.beatFxFlashMs).length;
const flashBefore = flashLive();
// AI-generated (Claude Code). Start of AI-generated text.
engine.setValue("[Channel1]", "slip_enabled", 1);
engine.setValue("[Channel1]", "loop_enabled", 1);
const blinkBefore = P.blinkTimer;
send(0x94, 0x43, 0x7F); // the Release FX is held at shutdown
send(0x90, 0x1E, 0x7F); // PAD FX1 on deck 1, pad 2 held at shutdown
send(0x97, 0x11, 0x7F);
// End of AI-generated text.
try { P.shutdown(); check("shutdown runs", true); } catch (e) { check("shutdown runs: " + e.message, false); }
// AI-generated (Claude Code). Start of AI-generated text.
check("release fx: shutdown with SHIFT + ON held -> hold 0", values["[ReleaseFX],hold"] === 0);
check("pad fx: shutdown with a pad held -> pad2 0", values["[PadFX_[Channel1]],pad2"] === 0);
// End of AI-generated text.
check("beat fx flash: shutdown with the effect on stops the timer", flashBefore === 1 && flashLive() === 0);
check("blink timer: shutdown with a flashing LED stops the timer", !!blinkBefore && !(blinkBefore in timers) && P.blinkTimer === 0);

console.log(failures ? failures + " FAILED" : "ALL PASSED");
process.exit(failures ? 1 : 0);

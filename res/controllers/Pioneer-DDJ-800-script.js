// Pioneer-DDJ-800-script.js
// ****************************************************************************
// * Mixxx mapping script file for the Pioneer DDJ-800.
// *
// * AI-generated (Claude Code). Derived from the MIDI message table that
// * rekordbox ships for this controller (MidiMappings/DDJ-800.midi.csv) and
// * from the DDJ-400/FLX4 mappings for shared Pioneer conventions.
// * The owner tested most controls on a DDJ-800 on 2026-10-26. Some controls
// * are not tested; see "Needs hardware verification" below.
// * No keep-alive SysEx is necessary: the knob, jog and button messages
// * do not depend on it.
// * End of AI-generated notice.
// ****************************************************************************
//
//  MIDI layout (from the rekordbox table):
//      0x90-0x93 / 0xB0-0xB3   Deck 1-4 buttons / knobs, jog wheels
//      0x94 / 0xB4             Beat FX
//      0x96 / 0xB6             Browser, crossfader, CFX, sampler volume, mic
//      0x97,0x99,0x9B,0x9D     Performance pads deck 1-4
//      0x98,0x9A,0x9C,0x9E     Performance pads deck 1-4 with SHIFT
//      0x9F / 0xBF             Controller state / settings (output)
//      Pad note = (pad mode - 1) * 0x10 + pad index (hot cue page 2: + 0x08)
//      High resolution knobs send MSB on CC n and LSB on CC n + 0x20.
//
//  Implemented:
//      * Browser: scroll, load, instant double (double press LOAD), zoom,
//        BROWSE push on a track opens the "Load to the Deck" prompt
//      * Deck: play, cue, sync/leader, master tempo, tempo range, tempo
//        slider, slip, reverse, slip reverse, vinyl mode, quantize,
//        track search, key sync/reset
//      * Jog wheels: scratch, pitch bend, search, loop in/out adjust,
//        SHIFT + jog slides the beat grid (the GRID ADJUST and GRID SLIDE
//        notes 0x79 and 0x0A, when held, make the jog adjust or slide it)
//      * Loop section: in/out, 4 beat (long press), reloop/exit,
//        1/2x / 2x when a loop is active, memory cue call prev/next
//        otherwise
//      * Memory cues: MEMORY stores a memory cue (or the active loop as a
//        memory loop), DELETE removes the one just stored or called
//      * Mixer: gain, 3-band EQ, channel faders, crossfader, headphone
//        cue, master cue, VU meters, fader start. After a side changes its
//        deck, TRIM, EQ, COLOR and the channel fader of that deck wait
//        (soft takeover in the script) until the control reaches the value
//        of the deck. The tempo slider has Mixxx's soft takeover.
//      * Sound Color FX: CFX buttons set [SoundColorFX],cfx1..4 (the engine
//        loads each button's preset), COLOR knobs drive the super knob
//      * Beat FX: effect selector, channel assign, depth, on/off
//      * Pad modes: Hot Cue, Pad FX1 / Pad FX2 (banks 1 and 2 of the engine's
//        Pad FX), Beat Jump, Sampler, Keyboard, Beat Loop, Key Shift
//
//  Needs hardware verification:
//      * Jog wheel resolution: 6480 ticks per turn, measured from a USB
//        capture of the deck in rekordbox (rekordbox's own constant too);
//        check that one turn moves 1.8 s in Mix Two
//      * Pad LED velocities (single colour vs. palette)
//      * Meaning of the "Permission_PadMode" page flags
//      * Jog LCD (sent over the vendor HID interface, not MIDI)

var PioneerDDJ800 = {
    // Defaults so that shutdown() is safe even if init() did not run.
    inputHandlers: [],
    connections: [],
    usedLeds: {},
    decks: [],
    numDecks: 0,
};

PioneerDDJ800.STATUS = {
    deckNote: 0x90,
    deckCC: 0xB0,
    fxNote: 0x94,
    fxCC: 0xB4,
    globalNote: 0x96,
    globalCC: 0xB6,
    padNote: 0x97,
    stateNote: 0x9F,
};

PioneerDDJ800.LED_ON = 0x7F;
PioneerDDJ800.LED_OFF = 0x00;

PioneerDDJ800.PAD_MODE = {
    hotCue: 0,
    padFx1: 1,
    beatJump: 2,
    sampler: 3,
    keyboard: 4,
    padFx2: 5,
    beatLoop: 6,
    keyShift: 7,
};

// Deck-channel notes of the pad mode buttons, indexed by PAD_MODE.
PioneerDDJ800.padModeButtons = [0x1B, 0x1E, 0x20, 0x22, 0x69, 0x6B, 0x6D, 0x6F];

// Deck-channel notes of the PARAMETER left/right buttons, indexed by PAD_MODE.
PioneerDDJ800.pageLeftButtons = [0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B];
PioneerDDJ800.pageRightButtons = [0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33];
// PARAMETER left/right with SHIFT (sampler bank change in every pad mode).
PioneerDDJ800.shiftPageLeftButtons = [0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08];
PioneerDDJ800.shiftPageRightButtons = [0x09, 0x7A, 0x7B, 0x7C, 0x7D, 0x7E, 0x7F, 0x00];

// Output notes the controller expects before it allows page changes.
PioneerDDJ800.pagePermissionNotes = [0x21, 0x63, 0x6A, 0x6C, 0x6E, 0x74, 0x75, 0x76];

// Hot cues A-P: two pages of 8 pads.
PioneerDDJ800.numHotCues = 16;

PioneerDDJ800.beatJumpSizes = [1, 1, 2, 2, 4, 4, 8, 8];
// AI-generated (Claude Code). Start of AI-generated text.
// BEAT LOOP pads at the start (manual p.54): 1/64 to 2 beats. PAGE doubles or
// halves them, from this set up to pads of 4 to 512 beats (beatLoopScale 1
// to 256; 512 is the engine's largest loop).
PioneerDDJ800.beatLoopSizes = [1 / 64, 1 / 32, 1 / 16, 1 / 8, 1 / 4, 1 / 2, 1, 2];
PioneerDDJ800.beatLoopScaleMin = 1;
PioneerDDJ800.beatLoopScaleMax = 256;
// End of AI-generated text.
// Keyboard and key shift share the manual's layout (p.53, p.55): top row
// +4..+7, bottom row 0..+3; PAGE moves it by 8 semitones.
PioneerDDJ800.keyboardSemitones = [4, 5, 6, 7, 0, 1, 2, 3];
PioneerDDJ800.keyShiftSemitones = PioneerDDJ800.keyboardSemitones;

// Beat FX channel selector positions (FX channel 0x94).
PioneerDDJ800.fxAssignTargets = {
    0x10: ["[Channel1]"],
    0x11: ["[Channel2]"],
    0x12: ["[Channel3]"],
    0x13: ["[Channel4]"],
    0x14: ["[Master]"],
    0x16: ["[Sampler]"],
    // In 2-channel mixer mode (the deck's default) the selector sends these
    // for positions 1-4 (owner's test, 2026-11-02): one channel each.
    0x1C: ["[Channel1]"],
    0x1D: ["[Channel2]"],
    0x1E: ["[Channel3]"],
    0x1F: ["[Channel4]"],
};

PioneerDDJ800.beatFxUnit = "[EffectRack1_EffectUnit1]";
PioneerDDJ800.beatFxSlot = "[EffectRack1_EffectUnit1_Effect1]";
// AI-generated (Claude Code). Start of AI-generated text.
// beatfx_select number (1-34, rekordbox's Beat FX order) of each BEAT FX
// SELECT position 1-14 of the DDJ-800.
PioneerDDJ800.beatFxSelectTable = [24, 2, 15, 4, 5, 6, 21, 8, 9, 10, 11, 12, 22, 23];
// End of AI-generated text.

PioneerDDJ800.instantDoubleWindowMs = 300;
// [Library],focused_widget value of the track table (FocusWidget::TracksTable).
PioneerDDJ800.FOCUS_TRACKS_TABLE = 3;
PioneerDDJ800.loopAdjustMultiply = 50;
PioneerDDJ800.gridAdjustTicks = 8;
// AI-generated (Claude Code). Start of AI-generated text.
// TEMPO slider steps of rekordbox, in percent of the speed. A range (a
// fraction, like [ChannelN],rateRange) up to maxRange uses that step. The
// epsilon keeps 0.06, 0.10 and 0.16 inside their rows.
PioneerDDJ800.tempoSteps = [
    {maxRange: 0.06, step: 0.02},
    {maxRange: 0.16, step: 0.04},
    {maxRange: Infinity, step: 0.5},
];
PioneerDDJ800.tempoRangeEpsilon = 1e-6;
// End of AI-generated text.
// GRID SLIDE / SHIFT + jog: fine enough to place the grid on a kick when
// zoomed in, yet a quarter turn still moves it about 80 ms.
PioneerDDJ800.gridSlideMsPerTick = 0.05;
// Super Fast Search: track time moved by one jog turn. rekordbox's value is
// not known; a guess to tune on the deck.
PioneerDDJ800.superFastSearchSecondsPerTurn = 30;
// SLIP REVERSE ends by itself after this many beats (manual p.21).
PioneerDDJ800.slipReverseBeats = 8;

PioneerDDJ800.getSetting = function(name, fallback) {
    const value = engine.getSetting(name);
    return value === undefined ? fallback : value;
};

PioneerDDJ800.deckGroup = function(deck) {
    return "[Channel" + (deck + 1) + "]";
};

// Messages on the deck note and CC statuses (not the pads, 0x97-0x9E) go
// through here. The MIDI channel of a message is the deck that sent it: the
// deck re-channels its own messages when DECK 1/3 or DECK 2/4 changes. The
// skin shows on each side the deck that last sent a message. The input
// selector notes 0x55 (DECK 1/2) and 0x56 (DECK 3/4) name the deck directly.
// LINE/PHONO notes (0x57, 0x46) do not change the side. The mixer strip
// (mixerStripNotes, mixerStripCCs) does not change the side either: only the
// deck section moves a side.
// AI-generated (Claude Code). Start of AI-generated text.
// CUE (headphones) and the fader start notes.
PioneerDDJ800.mixerStripNotes = [0x54, 0x66, 0x52];
// TRIM, EQ HI / MID / LOW and the channel fader, MSB and LSB (+0x20).
PioneerDDJ800.mixerStripCCs = [0x04, 0x07, 0x0B, 0x0F, 0x13, 0x24, 0x27, 0x2B, 0x2F, 0x33];
// End of AI-generated text.
PioneerDDJ800.bind = function(status, midino, callback) {
    const S = PioneerDDJ800.STATUS;
    const deck = (status & 0xF0) === S.deckNote || (status & 0xF0) === S.deckCC ? status & 0x0F : -1;
    if (deck < 0 || deck > 3 || (status !== S.deckNote + deck && status !== S.deckCC + deck)
            || (status === S.deckNote + deck && (midino === 0x57 || midino === 0x46))
            || (status === S.deckNote + deck && PioneerDDJ800.mixerStripNotes.includes(midino))
            || (status === S.deckCC + deck && PioneerDDJ800.mixerStripCCs.includes(midino))) {
        PioneerDDJ800.inputHandlers.push(midi.makeInputHandler(status, midino, callback));
        return;
    }
    const isToggle = status === S.deckNote + deck && (midino === 0x55 || midino === 0x56);
    PioneerDDJ800.inputHandlers.push(midi.makeInputHandler(status, midino, function(channel, control, value, st) {
        if (!isToggle) {
            PioneerDDJ800.showDeckOnSide(deck);
        } else if (value > 0) {
            PioneerDDJ800.setSideAlt(deck % 2 === 0 ? "left_deck_alt" : "right_deck_alt", midino === 0x56 ? 1 : 0);
        }
        callback(channel, control, value, st);
    }));
};

// Left side = decks 1 and 3 (index 0, 2), right side = decks 2 and 4 (1, 3).
// Writes only on change. Nothing to do with fewer than 3 decks.
PioneerDDJ800.showDeckOnSide = function(deck) {
    if (PioneerDDJ800.numDecks < 3) {
        return;
    }
    PioneerDDJ800.setSideAlt(deck % 2 === 0 ? "left_deck_alt" : "right_deck_alt", deck >= 2 ? 1 : 0);
};

// AI-generated (Claude Code). Start of AI-generated text.
// True when the side of deck index "deck" (0-3) shows that deck. With fewer
// than 3 decks every deck shows.
PioneerDDJ800.isShownDeck = function(deck) {
    if (PioneerDDJ800.numDecks < 3) {
        return true;
    }
    const alt = engine.getValue("[Skin]", deck % 2 === 0 ? "left_deck_alt" : "right_deck_alt") ? 1 : 0;
    return (deck >= 2 ? 1 : 0) === alt;
};
// End of AI-generated text.

PioneerDDJ800.setSideAlt = function(control, alt) {
    if (PioneerDDJ800.numDecks >= 3 && engine.getValue("[Skin]", control) !== alt) {
        // AI-generated (Claude Code). Start of AI-generated text.
        // A pad held on the deck that the side leaves gets its release now.
        const sideDeck = control === "left_deck_alt" ? 0 : 1;
        PioneerDDJ800.releaseHeldPads(sideDeck);
        PioneerDDJ800.releaseHeldPads(sideDeck + 2);
        // End of AI-generated text.
        engine.setValue("[Skin]", control, alt);
        // The side now has the other deck: its strip controls are in the
        // positions of the old deck. Not while the position report at start
        // sets the sides.
        if (!PioneerDDJ800.startReportOpen) {
            PioneerDDJ800.startPickup((control === "left_deck_alt" ? 0 : 1) + 2 * alt);
        }
    }
};

// AI-generated (Claude Code). Start of AI-generated text.
// Soft takeover of the mixer strip (TRIM, EQ, channel fader, COLOR) after a
// side changes its deck. Mixxx's own soft takeover is not used: it always
// ignores the first value, which would block the position report at start,
// and it lets fast movements through. Instead a deck waits for pickup until
// the control gets close to the software value or crosses it.
PioneerDDJ800.pickupDistance = 0.02;
// Time in which the position report at start can set the sides, in ms.
PioneerDDJ800.startReportMs = 1000;
PioneerDDJ800.stripPickup = {};
// AI-generated (Claude Code). Start of AI-generated text.
// Half period of the flashing BEAT FX ON/OFF button, in ms. The manual
// (p.65) gives no rate.
PioneerDDJ800.beatFxFlashMs = 250;
PioneerDDJ800.beatFxFlashTimer = 0;
// End of AI-generated text.
// Last physical value of each strip control per side, from any deck of the side.
PioneerDDJ800.stripLast = {};

PioneerDDJ800.stripControls = function(deck) {
    const group = PioneerDDJ800.deckGroup(deck);
    const eqGroup = "[EqualizerRack1_" + group + "_Effect1]";
    return {
        trim: [group, "pregain"],
        eqHigh: [eqGroup, "parameter3"],
        eqMid: [eqGroup, "parameter2"],
        eqLow: [eqGroup, "parameter1"],
        fader: [group, "volume"],
        color: ["[QuickEffectRack1_" + group + "]", "super1"],
    };
};

PioneerDDJ800.startPickup = function(deck) {
    for (const name of Object.keys(PioneerDDJ800.stripControls(deck))) {
        PioneerDDJ800.stripPickup[deck + name] = true;
    }
};

// Sets a strip control of a deck from a controller value (0..1).
PioneerDDJ800.setStrip = function(deck, name, value) {
    const [group, key] = PioneerDDJ800.stripControls(deck)[name];
    // The last value is kept on every message, so a jump over the software
    // value is seen even when it happens at the deck change.
    const lastId = (deck % 2) + name;
    const last = lastId in PioneerDDJ800.stripLast ? PioneerDDJ800.stripLast[lastId] : null;
    PioneerDDJ800.stripLast[lastId] = value;
    if (PioneerDDJ800.stripPickup[deck + name]) {
        const current = engine.getParameter(group, key);
        const crossed = last !== null && (last - current) * (value - current) <= 0;
        if (!crossed && Math.abs(value - current) > PioneerDDJ800.pickupDistance) {
            return;
        }
        delete PioneerDDJ800.stripPickup[deck + name];
    }
    engine.setParameter(group, key, value);
};
// End of AI-generated text.

PioneerDDJ800.bindButton = function(status, midino, onPress) {
    PioneerDDJ800.bind(status, midino, function(_channel, _control, value) {
        if (value > 0) {
            onPress();
        }
    });
};

// Combines a 14 bit MSB/LSB pair and calls onValue with 0..1.
PioneerDDJ800.bindHiRes = function(status, midinoMSB, onValue) {
    let msb = 0;
    PioneerDDJ800.bind(status, midinoMSB, function(_channel, _control, value) {
        msb = value;
    });
    PioneerDDJ800.bind(status, midinoMSB + 0x20, function(_channel, _control, value) {
        onValue(((msb << 7) | value) / 0x3FFF);
    });
};

// AI-generated (Claude Code). Start of AI-generated text.
// An LED state for setLed: the LED flashes. All flashing LEDs share one
// timer, so they flash together. The timer runs only while an LED flashes.
PioneerDDJ800.BLINK = "blink";
// Half period of a flashing LED, in ms. The manual gives no rate; the same
// as the BEAT FX ON/OFF button.
PioneerDDJ800.blinkMs = 250;
PioneerDDJ800.blinkTimer = 0;
PioneerDDJ800.blinkPhase = true;
PioneerDDJ800.blinkingLeds = {};
PioneerDDJ800.blinkCount = 0;

PioneerDDJ800.sendLed = function(status, midino, on) {
    midi.sendShortMsg(status, midino, on ? PioneerDDJ800.LED_ON : PioneerDDJ800.LED_OFF);
    PioneerDDJ800.usedLeds[status * 0x80 + midino] = true;
};

// on: true, false or PioneerDDJ800.BLINK.
PioneerDDJ800.setLed = function(status, midino, on) {
    const id = status * 0x80 + midino;
    if (on === PioneerDDJ800.BLINK) {
        if (PioneerDDJ800.blinkingLeds[id]) {
            return;
        }
        if (!PioneerDDJ800.blinkCount) {
            PioneerDDJ800.blinkPhase = true;
        }
        PioneerDDJ800.blinkingLeds[id] = true;
        PioneerDDJ800.blinkCount++;
        PioneerDDJ800.sendLed(status, midino, PioneerDDJ800.blinkPhase);
    } else {
        if (PioneerDDJ800.blinkingLeds[id]) {
            delete PioneerDDJ800.blinkingLeds[id];
            PioneerDDJ800.blinkCount--;
        }
        PioneerDDJ800.sendLed(status, midino, on);
    }
    PioneerDDJ800.updateBlinkTimer();
};

PioneerDDJ800.stopBlinkTimer = function() {
    if (PioneerDDJ800.blinkTimer) {
        engine.stopTimer(PioneerDDJ800.blinkTimer);
        PioneerDDJ800.blinkTimer = 0;
    }
};

// Stops the flashing of every pad LED of a deck, without a message: the pads
// of the new pad mode get their state from refreshPads. The pads of the old
// mode do not show while the deck is in another mode.
PioneerDDJ800.stopPadBlinks = function(deck) {
    const padStatus = PioneerDDJ800.STATUS.padNote + deck * 2;
    for (const id in PioneerDDJ800.blinkingLeds) {
        const status = Math.floor(id / 0x80);
        if (status === padStatus || status === padStatus + 1) {
            delete PioneerDDJ800.blinkingLeds[id];
            PioneerDDJ800.blinkCount--;
        }
    }
    PioneerDDJ800.updateBlinkTimer();
};

PioneerDDJ800.updateBlinkTimer = function() {
    if (!PioneerDDJ800.blinkCount) {
        PioneerDDJ800.stopBlinkTimer();
    } else if (!PioneerDDJ800.blinkTimer) {
        PioneerDDJ800.blinkTimer = engine.beginTimer(PioneerDDJ800.blinkMs, PioneerDDJ800.blinkTick);
    }
};

PioneerDDJ800.blinkTick = function() {
    PioneerDDJ800.blinkPhase = !PioneerDDJ800.blinkPhase;
    for (const id in PioneerDDJ800.blinkingLeds) {
        PioneerDDJ800.sendLed(Math.floor(id / 0x80), id % 0x80, PioneerDDJ800.blinkPhase);
    }
};

// The SLIP button (manual p.58) is lit while slip mode is on and flashes
// while the track plays on in the background: slip is on and a loop or roll,
// a reverse or a scratch moves the sound away from the background position.
PioneerDDJ800.isSlipping = function(deck) {
    const group = PioneerDDJ800.deckGroup(deck);
    return engine.getValue(group, "loop_enabled") > 0
        || engine.getValue(group, "reverseroll") > 0
        || engine.getValue(group, "reverse") > 0
        || PioneerDDJ800.decks[deck].scratching;
};

PioneerDDJ800.updateSlipLed = function(deck) {
    const group = PioneerDDJ800.deckGroup(deck);
    const note = PioneerDDJ800.STATUS.deckNote + deck;
    let on = false;
    if (engine.getValue(group, "slip_enabled") > 0) {
        on = PioneerDDJ800.isSlipping(deck) ? PioneerDDJ800.BLINK : true;
    }
    PioneerDDJ800.setLed(note, 0x40, on);
};
// End of AI-generated text.

PioneerDDJ800.connect = function(group, key, callback) {
    const connection = engine.makeConnection(group, key, callback);
    if (connection) {
        connection.trigger();
        PioneerDDJ800.connections.push(connection);
    }
    return connection;
};

PioneerDDJ800.connectLed = function(group, key, status, midino) {
    PioneerDDJ800.connect(group, key, function(value) {
        PioneerDDJ800.setLed(status, midino, value > 0);
    });
};

// AI-generated (Claude Code). Start of AI-generated text.
// The BEAT FX ON/OFF button flashes while the effect is on (manual p.65).
// It starts on. At most one timer runs.
PioneerDDJ800.stopBeatFxFlash = function() {
    if (PioneerDDJ800.beatFxFlashTimer) {
        engine.stopTimer(PioneerDDJ800.beatFxFlashTimer);
        PioneerDDJ800.beatFxFlashTimer = 0;
    }
};

PioneerDDJ800.setBeatFxFlash = function(status, midino, enabled) {
    PioneerDDJ800.stopBeatFxFlash();
    if (!enabled) {
        PioneerDDJ800.setLed(status, midino, false);
        return;
    }
    let on = true;
    PioneerDDJ800.setLed(status, midino, true);
    PioneerDDJ800.beatFxFlashTimer = engine.beginTimer(PioneerDDJ800.beatFxFlashMs, function() {
        on = !on;
        PioneerDDJ800.setLed(status, midino, on);
    });
};

// Fader start "back" message (manual p.62-63): a paused deck gets its cue
// point at the current position. A playing deck goes back to the cue point
// and stops.
PioneerDDJ800.faderStartBack = function(group) {
    engine.setValue(group, engine.getValue(group, "play") ? "cue_gotoandstop" : "cue_set", 1);
};
// End of AI-generated text.

PioneerDDJ800.toggle = function(group, key) {
    engine.setValue(group, key, !engine.getValue(group, key));
};

PioneerDDJ800.relative = function(value) {
    return value < 0x40 ? value : value - 0x80;
};

//
// Init / shutdown
//

PioneerDDJ800.init = function() {
    PioneerDDJ800.inputHandlers = [];
    PioneerDDJ800.connections = [];
    PioneerDDJ800.usedLeds = {};
    PioneerDDJ800.stopBlinkTimer();
    PioneerDDJ800.blinkingLeds = {};
    PioneerDDJ800.blinkCount = 0;

    PioneerDDJ800.vinylModeDefault = PioneerDDJ800.getSetting("vinylModeDefault", true);
    PioneerDDJ800.jogResolution = PioneerDDJ800.getSetting("jogResolution", 6480);
    PioneerDDJ800.inputSelectPassthrough = PioneerDDJ800.getSetting("inputSelectPassthrough", false);

    // Tells the skin a DDJ-800 is connected (its BEAT FX channel selector
    // then owns the S 3 1 2 4 M indicator). The skin creates the control.
    engine.setValue("[Skin]", "ddj800_connected", 1);

    PioneerDDJ800.numDecks = Math.min(4, engine.getValue("[App]", "num_decks"));
    // Both sides start on deck 1 / 2. The request for all positions sent below
    // resends the switch positions; the reply is expected to include the
    // DECK 1/3 and DECK 2/4 notes (to be confirmed on hardware) and sets the
    // sides. If not, the first message from a deck sets its side. The deck has no other state request.
    for (const control of ["left_deck_alt", "right_deck_alt"]) {
        if (engine.getValue("[Skin]", control) !== 0) {
            engine.setValue("[Skin]", control, 0);
        }
    }
    // One sampler bank for the whole controller.
    PioneerDDJ800.samplerBank = 0;
    PioneerDDJ800.decks = [];
    for (let deck = 0; deck < PioneerDDJ800.numDecks; deck++) {
        PioneerDDJ800.decks.push({
            shift: false,
            vinylMode: PioneerDDJ800.vinylModeDefault,
            padMode: PioneerDDJ800.PAD_MODE.hotCue,
            beatJumpScale: 1,
            beatLoopScale: 1,
            keyboardBase: 0,
            keyShiftBase: 0,
            // Hot cue keyboard mode plays; 0 until the DJ picks one with a pad.
            keyboardCue: 0,
            loopAdjustIn: false,
            loopAdjustOut: false,
            gridAdjust: false,
            gridSlide: false,
            gridTicks: 0,
            lastLoadPress: 0,
            slipReverseTimer: 0,
            // A touch on the jog top scratches the track (vinyl mode).
            scratching: false,
            // Pad index -> [group, key] of a momentary pad control that is held.
            heldPads: {},
        });
    }

    PioneerDDJ800.stripPickup = {};
    PioneerDDJ800.stripLast = {};
    PioneerDDJ800.startReportOpen = PioneerDDJ800.numDecks >= 3;
    if (PioneerDDJ800.startReportOpen) {
        PioneerDDJ800.startReportTimer = engine.beginTimer(PioneerDDJ800.startReportMs, function() {
            PioneerDDJ800.startReportOpen = false;
            PioneerDDJ800.startReportTimer = 0;
        }, true);
    }

    PioneerDDJ800.initBrowser();
    PioneerDDJ800.initMixer();
    PioneerDDJ800.initCfx();
    PioneerDDJ800.initBeatFx();
    for (let deck = 0; deck < PioneerDDJ800.numDecks; deck++) {
        PioneerDDJ800.initDeck(deck);
        PioneerDDJ800.initJog(deck);
        PioneerDDJ800.initPads(deck);
        for (const note of PioneerDDJ800.pagePermissionNotes) {
            PioneerDDJ800.setLed(PioneerDDJ800.STATUS.deckNote + deck, note, true);
        }
        PioneerDDJ800.updateVinylLed(deck);
        PioneerDDJ800.selectPadMode(deck, PioneerDDJ800.PAD_MODE.hotCue);
    }

    // AI-generated (Claude Code). Start of AI-generated text.
    // Note 46 on the state channel (9F 46) is the Mixer Mode setting in
    // rekordbox's MIDI table for the DDJ-800. After power-on the deck also
    // sends each TRIM and EQ message of channel 1 / 2 on channel 3 / 4. With 3
    // or 4 decks that copy moves deck 3 / 4, so the value 00, which stops the
    // copy, goes out one time. 7F is never sent: its full effect is not known.
    // It goes out before the position request, so the reply has no copies.
    PioneerDDJ800.mixerModeSent = false;
    PioneerDDJ800.connect("[App]", "num_decks", function(value) {
        if (value >= 3 && !PioneerDDJ800.mixerModeSent) {
            PioneerDDJ800.mixerModeSent = true;
            midi.sendShortMsg(PioneerDDJ800.STATUS.stateNote, PioneerDDJ800.MIXER_MODE_NOTE, 0x00);
        }
    });
    // End of AI-generated text.

    // Ask the deck for the positions of its knobs and faders, as rekordbox
    // does at connect. It never sends them by itself, and the reply leaves
    // out MASTER, BOOTH and the headphone knobs.
    midi.sendSysexMsg(PioneerDDJ800.SYSEX_SEND_ALL, PioneerDDJ800.SYSEX_SEND_ALL.length);
};

// DDJ-800 host command 0x03 (seen in a USB capture of rekordbox):
// resend every knob, fader and switch position.
PioneerDDJ800.SYSEX_SEND_ALL = [0xF0, 0x00, 0x40, 0x05, 0x00, 0x00, 0x02, 0x09, 0x00, 0x03, 0x01, 0xF7];
// AI-generated (Claude Code). Start of AI-generated text.
// Mixer Mode setting, on the state channel (STATUS.stateNote).
PioneerDDJ800.MIXER_MODE_NOTE = 0x46;
// End of AI-generated text.

PioneerDDJ800.shutdown = function() {
    PioneerDDJ800.stopBeatFxFlash();
    PioneerDDJ800.stopBlinkTimer();
    // AI-generated (Claude Code). Start of AI-generated text.
    PioneerDDJ800.endReleaseFx();
    // End of AI-generated text.
    if (PioneerDDJ800.startReportTimer) {
        engine.stopTimer(PioneerDDJ800.startReportTimer);
        PioneerDDJ800.startReportTimer = 0;
    }
    engine.setValue("[Skin]", "ddj800_connected", 0);
    engine.setValue("[Skin]", "ddj800_mic_on", 0);
    engine.setValue("[Skin]", "ddj800_mic1_level", 0);
    engine.setValue("[Skin]", "ddj800_mic2_level", 0);
    engine.setValue("[Skin]", "ddj800_mic_eq_hi", 0.5);
    engine.setValue("[Skin]", "ddj800_mic_eq_low", 0.5);
    for (let deck = 0; deck < PioneerDDJ800.numDecks; deck++) {
        // AI-generated (Claude Code). Start of AI-generated text.
        PioneerDDJ800.releaseHeldPads(deck);
        // End of AI-generated text.
        if (PioneerDDJ800.decks[deck].slipReverseTimer) {
            engine.stopTimer(PioneerDDJ800.decks[deck].slipReverseTimer);
        }
        engine.scratchDisable(deck + 1);
        engine.setValue(PioneerDDJ800.deckGroup(deck), "platter_touch", 0);
    }
    for (const connection of PioneerDDJ800.connections) {
        connection.disconnect();
    }
    for (const handler of PioneerDDJ800.inputHandlers) {
        handler.disconnect();
    }
    for (const key in PioneerDDJ800.usedLeds) {
        const status = Math.floor(key / 0x80);
        midi.sendShortMsg(status, key % 0x80, PioneerDDJ800.LED_OFF);
    }
};

//
// Browser
//

PioneerDDJ800.initBrowser = function() {
    const S = PioneerDDJ800.STATUS;
    const loadPromptOpen = function() {
        return engine.getValue("[Library]", "load_prompt") > 0;
    };

    PioneerDDJ800.bind(S.globalCC, 0x40, function(_channel, _control, value) {
        // While the "Load to the Deck" prompt is open, turning picks the deck.
        if (loadPromptOpen()) {
            engine.setValue("[Library]", "load_prompt_select", PioneerDDJ800.relative(value));
            return;
        }
        engine.setValue("[Library]", "MoveVertical", PioneerDDJ800.relative(value));
    });
    // BROWSE +SHIFT: waveform zoom for all decks.
    PioneerDDJ800.bind(S.globalCC, 0x64, function(_channel, _control, value) {
        // Turn right to enlarge the waveform. The engine's "zoom_down" zooms in.
        const key = PioneerDDJ800.relative(value) > 0 ? "waveform_zoom_down" : "waveform_zoom_up";
        for (let deck = 0; deck < PioneerDDJ800.numDecks; deck++) {
            engine.setValue(PioneerDDJ800.deckGroup(deck), key, 1);
        }
    });
    // BROWSE press (+SHIFT): opens a folder ("Library Forward"). On a track it
    // opens the "Load to the Deck" prompt; while it is open, the DJ either
    // turns and pushes BROWSE again, or presses a deck's LOAD button.
    const browsePress = function() {
        const onTrack = engine.getValue("[Library]", "focused_widget") ===
                PioneerDDJ800.FOCUS_TRACKS_TABLE;
        if (loadPromptOpen() || onTrack) {
            engine.setValue("[Library]", "load_prompt_push", 1);
            engine.setValue("[Library]", "load_prompt_push", 0);
            return;
        }
        engine.setValue("[Library]", "GoToItem", 1);
    };
    PioneerDDJ800.bindButton(S.globalNote, 0x41, browsePress);
    PioneerDDJ800.bindButton(S.globalNote, 0x42, browsePress);
    // AI-generated (Claude Code). Start of AI-generated text.
    // BACK: with the drill-in sidebar it goes up one breadcrumb step (from
    // the track list it goes to the sidebar first); with the tree sidebar it
    // moves the focus back, as before. SHIFT + BACK moves the focus forward.
    PioneerDDJ800.bindButton(S.globalNote, 0x65, function() {
        if (engine.getValue("[Library]", "sidebar_drillin") > 0) {
            engine.setValue("[Library]", "GoBack", 1);
            return;
        }
        engine.setValue("[Library]", "MoveFocusBackward", 1);
    });
    // End of AI-generated text.
    PioneerDDJ800.bindButton(S.globalNote, 0x66, function() {
        engine.setValue("[Library]", "MoveFocusForward", 1);
    });
    PioneerDDJ800.bindButton(S.globalNote, 0x7A, function() {
        PioneerDDJ800.toggle("[Skin]", "show_maximized_library");
    });
    // BROWSE VIEW long press ("Tag Track" in rekordbox): add to Auto DJ.
    PioneerDDJ800.bindButton(S.globalNote, 0x67, function() {
        engine.setValue("[Library]", "AutoDjAddBottom", 1);
    });
    // BROWSE VIEW +SHIFT ("Related Tracks", 0x68) has no Mixxx equivalent yet.

    const loadNotes = [0x46, 0x47, 0x48, 0x49];
    const ejectNotes = [0x5D, 0x6D, 0x5E, 0x6F];
    for (let deck = 0; deck < PioneerDDJ800.numDecks; deck++) {
        PioneerDDJ800.bindButton(S.globalNote, loadNotes[deck], function() {
            // With the prompt open, LOAD picks this deck.
            if (loadPromptOpen()) {
                engine.setValue("[Library]", "load_prompt_load", deck + 1);
                return;
            }
            PioneerDDJ800.loadPressed(deck);
        });
        PioneerDDJ800.bindButton(S.globalNote, ejectNotes[deck], function() {
            engine.setValue(PioneerDDJ800.deckGroup(deck), "eject", 1);
        });
    }
};

// AI-generated (Claude Code). Start of AI-generated text.
// A second press within the window clones the deck that the other side of
// the controller operates now (rekordbox "Instant Double"; manual p.12).
// Returns that deck as a number from 1 to 4 for the LOAD of deck index
// "deck" (0-3). A deck above numDecks gives the lower deck of that side.
PioneerDDJ800.instantDoubleSource = function(deck) {
    const otherSideControl = deck % 2 === 0 ? "right_deck_alt" : "left_deck_alt";
    const lowerDeck = deck % 2 === 0 ? 2 : 1;
    const source = lowerDeck + (engine.getValue("[Skin]", otherSideControl) ? 2 : 0);
    return source > PioneerDDJ800.numDecks ? lowerDeck : source;
};
// End of AI-generated text.

PioneerDDJ800.loadPressed = function(deck) {
    const state = PioneerDDJ800.decks[deck];
    const group = PioneerDDJ800.deckGroup(deck);
    const now = Date.now();
    if (now - state.lastLoadPress < PioneerDDJ800.instantDoubleWindowMs) {
        engine.setValue(group, "CloneFromDeck", PioneerDDJ800.instantDoubleSource(deck));
        state.lastLoadPress = 0;
        return;
    }
    state.lastLoadPress = now;
    engine.setValue(group, "LoadSelectedTrack", 1);
};

//
// Mixer
//

PioneerDDJ800.initMixer = function() {
    const S = PioneerDDJ800.STATUS;

    PioneerDDJ800.bindHiRes(S.globalCC, 0x1F, function(value) {
        engine.setParameter("[Master]", "crossfader", value);
    });
    // MASTER LEVEL, BOOTH LEVEL and HEADPHONES MIXING / LEVEL drive Mix Two's
    // main, booth and headphone controls with both audio targets. The deck
    // does not apply them to the sound it gets from Mix Two (owner's test,
    // 2026-10-31, HARDWARE target), although rekordbox's table leaves them
    // unassigned. The deck cannot report them at start, so they take
    // effect when they first move.
    const levelKnob = function(cc, key) {
        PioneerDDJ800.bindHiRes(S.globalCC, cc, function(value) {
            engine.setParameter("[Master]", key, value);
        });
    };
    levelKnob(0x08, "gain");
    levelKnob(0x09, "booth_gain");
    levelKnob(0x0C, "headMix");
    levelKnob(0x0D, "headGain");
    PioneerDDJ800.bindHiRes(S.globalCC, 0x03, function(value) {
        const numSamplers = engine.getValue("[App]", "num_samplers");
        for (let i = 1; i <= numSamplers; i++) {
            engine.setParameter("[Sampler" + i + "]", "volume", value);
        }
    });

    // MASTER CUE: put the main mix on the headphone cue bus, as on Pioneer
    // mixers ([Master],main_cue; also the CUE button under MASTER LEVEL on
    // screen).
    const masterCue = function() { PioneerDDJ800.toggle("[Master]", "main_cue"); };
    PioneerDDJ800.bindButton(S.globalNote, 0x63, masterCue);
    PioneerDDJ800.bindButton(S.globalNote, 0x62, masterCue);
    PioneerDDJ800.connectLed("[Master]", "main_cue", S.globalNote, 0x63);
    PioneerDDJ800.connectLed("[Master]", "main_cue", S.globalNote, 0x62);

    // Crossfader start (sent by the controller when fader start is enabled).
    // AI-generated (Claude Code). Start of AI-generated text.
    // With 3 or 4 decks a side of the controller shows one of two decks (1/3
    // or 2/4). The hidden deck of that side does not start or go back.
    // End of AI-generated text.
    const crossfaderStart = function(orientation, action) {
        for (let deck = 0; deck < PioneerDDJ800.numDecks; deck++) {
            const group = PioneerDDJ800.deckGroup(deck);
            if (engine.getValue(group, "orientation") === orientation && PioneerDDJ800.isShownDeck(deck)) {
                action(group);
            }
        }
    };
    const startDeck = function(group) { engine.setValue(group, "play", 1); };
    PioneerDDJ800.bindButton(S.globalNote, 0x50, function() { crossfaderStart(0, startDeck); });
    PioneerDDJ800.bindButton(S.globalNote, 0x51, function() { crossfaderStart(2, startDeck); });
    PioneerDDJ800.bindButton(S.globalNote, 0x52, function() { crossfaderStart(0, PioneerDDJ800.faderStartBack); });
    PioneerDDJ800.bindButton(S.globalNote, 0x53, function() { crossfaderStart(2, PioneerDDJ800.faderStartBack); });

    // The deck mixes the mic in hardware. The skin only shows these values.
    PioneerDDJ800.bindHiRes(S.globalCC, 0x05, function(value) {
        engine.setValue("[Skin]", "ddj800_mic1_level", value);
    });
    PioneerDDJ800.bindHiRes(S.globalCC, 0x06, function(value) {
        engine.setValue("[Skin]", "ddj800_mic2_level", value);
    });
    PioneerDDJ800.bindHiRes(S.globalCC, 0x07, function(value) {
        engine.setValue("[Skin]", "ddj800_mic_eq_hi", value);
    });
    PioneerDDJ800.bindHiRes(S.globalCC, 0x0F, function(value) {
        engine.setValue("[Skin]", "ddj800_mic_eq_low", value);
    });
    PioneerDDJ800.bindButton(S.globalNote, 0x6B, function() {
        engine.setValue("[Skin]", "ddj800_mic_on", 1);
    });
    PioneerDDJ800.bindButton(S.globalNote, 0x6A, function() {
        engine.setValue("[Skin]", "ddj800_mic_on", 0);
    });
};

//
// Sound Color FX
//

PioneerDDJ800.initCfx = function() {
    const S = PioneerDDJ800.STATUS;
    const knobs = [0x17, 0x18, 0x19, 0x1A];
    for (let channel = 0; channel < 4; channel++) {
        PioneerDDJ800.bindHiRes(S.globalCC, knobs[channel], function(value) {
            PioneerDDJ800.setStrip(channel, "color", value);
        });
    }
    // The CFX state lives in [SoundColorFX],cfx1..cfx4, shared with the
    // on-screen buttons under HEADPHONES. A press goes to the engine, which
    // applies the rules (Mix Two, beyond rekordbox, where SHIFT + CFX is the
    // same as CFX):
    //   CFX on an off effect: only that one is on.
    //   CFX on an on effect: all off.
    //   SHIFT + CFX: only that one turns on or off, so several can be on.
    for (let cfx = 0; cfx < 4; cfx++) {
        PioneerDDJ800.bindButton(S.globalNote, 0x00 + cfx, function() { PioneerDDJ800.pressCfx(cfx, false); });
        PioneerDDJ800.bindButton(S.globalNote, 0x08 + cfx, function() { PioneerDDJ800.pressCfx(cfx, true); });
    }
    // No CFX LED output. In general-MIDI mode (Mix Two) the deck ignores
    // host messages for the CFX LEDs and keeps them steadily lit; only
    // rekordbox's verified mode lets it flash the selected one, and Mix Two
    // must not imitate that handshake. The selection shows on screen.
    // With no CFX selected the COLOR knobs do nothing, as in rekordbox,
    // which starts with none selected.
};

PioneerDDJ800.pressCfx = function(cfx, shift) {
    const key = "cfx" + (cfx + 1) + (shift ? "_press_shift" : "_press");
    engine.setValue("[SoundColorFX]", key, 1);
    engine.setValue("[SoundColorFX]", key, 0);
};

//
// Beat FX
//

PioneerDDJ800.initBeatFx = function() {
    const S = PioneerDDJ800.STATUS;
    const unit = PioneerDDJ800.beatFxUnit;
    const slot = PioneerDDJ800.beatFxSlot;

    // AI-generated (Claude Code). Start of AI-generated text.
    // FX SELECT positions 0x20-0x2D load the effect printed at that position
    // by identity: beatfx_select is the number of the effect in rekordbox's
    // Beat FX list. It also works when an effect is hidden in Preferences.
    PioneerDDJ800.beatFxSelectTable.forEach(function(number, position) {
        PioneerDDJ800.bindButton(S.fxNote, 0x20 + position, function() {
            engine.setValue(slot, "beatfx_select", number);
        });
    });
    // End of AI-generated text.

    Object.keys(PioneerDDJ800.fxAssignTargets).forEach(function(note) {
        PioneerDDJ800.bindButton(S.fxNote, Number(note), function() {
            PioneerDDJ800.assignBeatFx(PioneerDDJ800.fxAssignTargets[note]);
        });
    });

    // LEVEL/DEPTH is the effect's own depth (its meta knob, as the DDJ-800
    // has one knob per effect). The unit's dry/wet stays fully wet; the
    // Mix Two BEAT FX add the dry sound themselves.
    // Mixxx's meta knob uses soft takeover on each linked parameter, so
    // after a new effect loads the knob would be ignored until it crosses
    // the effect's default. A hardware knob must act at once: set the Mix
    // Two BEAT FX depth (always parameter2: beat is parameter1) directly as
    // well, which also keeps the takeover in step.
    engine.setParameter(unit, "mix", 1);
    PioneerDDJ800.levelDepth = 0.5;
    const levelDepth = function(value) {
        PioneerDDJ800.levelDepth = value;
        engine.setParameter(slot, "parameter2", value);
        engine.setParameter(slot, "meta", value);
    };
    PioneerDDJ800.bindHiRes(S.fxCC, 0x02, levelDepth);
    // A new effect starts at the knob's position.
    PioneerDDJ800.connect(slot, "loaded_effect", function() {
        levelDepth(PioneerDDJ800.levelDepth);
    });
    PioneerDDJ800.bind(S.fxNote, 0x47, function(_channel, _control, value) {
        // AI-generated (Claude Code). Start of AI-generated text.
        // When SHIFT goes up before ON, the release of SHIFT + ON comes on
        // this note: it ends the Release FX and does not touch the Beat FX.
        if (value === 0) {
            PioneerDDJ800.endReleaseFx();
            return;
        }
        // End of AI-generated text.
        PioneerDDJ800.toggle(slot, "enabled");
    });
    // AI-generated (Claude Code). Start of AI-generated text.
    // SHIFT + ON: the Release FX plays while the button is held. The engine
    // turns the Beat FX off itself.
    PioneerDDJ800.releaseFxHeld = false;
    PioneerDDJ800.bind(S.fxNote, 0x43, function(_channel, _control, value) {
        if (value > 0) {
            PioneerDDJ800.releaseFxHeld = true;
            engine.setValue("[ReleaseFX]", "hold", 1);
        } else {
            PioneerDDJ800.endReleaseFx();
        }
    });
    // ON/OFF light: flashing while the Beat FX is on (manual p.65), steady
    // while the Release FX plays, else off.
    const updateOnLed = function() {
        if (engine.getValue(slot, "enabled") > 0) {
            PioneerDDJ800.setBeatFxFlash(S.fxNote, 0x47, true);
        } else {
            PioneerDDJ800.stopBeatFxFlash();
            PioneerDDJ800.setLed(S.fxNote, 0x47, engine.getValue("[ReleaseFX]", "active") > 0);
        }
    };
    PioneerDDJ800.connect(slot, "enabled", updateOnLed);
    PioneerDDJ800.connect("[ReleaseFX]", "active", updateOnLed);
    // End of AI-generated text.

    // AI-generated (Claude Code). Start of AI-generated text.
    // BEAT </>: step the effect's first parameter, which is the BEAT
    // fraction of the Mix Two BEAT FX. It has 9, 11 or 22 steps, so the
    // script does not use a normalised step. The control's raw value is the
    // step number (0 to steps - 1), and a value outside the range is brought
    // back into it (ControlPotmeterBehavior::setFilter), so one step up or
    // down also stops at both ends. SHIFT + BEAT < resets the control to its
    // default, which is 1 beat for every Beat FX (the default of the
    // manifest parameter, set in EffectKnobParameterSlot::loadParameter),
    // and also returns the unit to AUTO mode (the tempo of the deck).
    // SHIFT + BEAT > is one tap of the TAP mode (DDJ-800 manual p.64-66): the
    // effect unit measures the tempo and switches to TAP mode after the third
    // tap (fx_bpm_tap, fx_bpm_mode).
    // End of AI-generated text.
    const stepBeat = function(delta) {
        // AI-generated (Claude Code). Start of AI-generated text.
        // While a Pad FX pad is held, BEAT < > change the beat of that pad.
        if (PioneerDDJ800.padFxBeat(delta)) {
            return;
        }
        // End of AI-generated text.
        engine.setValue(slot, "parameter1", engine.getValue(slot, "parameter1") + delta);
    };
    PioneerDDJ800.bindButton(S.fxNote, 0x4A, function() { stepBeat(-1); });
    PioneerDDJ800.bindButton(S.fxNote, 0x4B, function() { stepBeat(1); });
    PioneerDDJ800.bindButton(S.fxNote, 0x66, function() {
        engine.setValue(unit, "fx_bpm_mode", 0);
        engine.reset(slot, "parameter1");
    });
    PioneerDDJ800.bindButton(S.fxNote, 0x6B, function() {
        engine.setValue(unit, "fx_bpm_tap", 1);
        engine.setValue(unit, "fx_bpm_tap", 0);
    });
};

// AI-generated (Claude Code). Start of AI-generated text.
// Ends a Release FX that SHIFT + ON started (hold back to 0), one time.
PioneerDDJ800.endReleaseFx = function() {
    if (PioneerDDJ800.releaseFxHeld) {
        PioneerDDJ800.releaseFxHeld = false;
        engine.setValue("[ReleaseFX]", "hold", 0);
    }
};
// End of AI-generated text.

PioneerDDJ800.assignBeatFx = function(targets) {
    const unit = PioneerDDJ800.beatFxUnit;
    const all = ["[Channel1]", "[Channel2]", "[Channel3]", "[Channel4]", "[Master]"];
    for (const target of all) {
        engine.setValue(unit, "group_" + target + "_enable", targets.indexOf(target) >= 0 ? 1 : 0);
    }
    const numSamplers = engine.getValue("[App]", "num_samplers");
    const samplersOn = targets.indexOf("[Sampler]") >= 0 ? 1 : 0;
    for (let i = 1; i <= numSamplers; i++) {
        engine.setValue(unit, "group_[Sampler" + i + "]_enable", samplersOn);
    }
};

//
// Deck
//

PioneerDDJ800.initDeck = function(deck) {
    const S = PioneerDDJ800.STATUS;
    const note = S.deckNote + deck;
    const cc = S.deckCC + deck;
    const group = PioneerDDJ800.deckGroup(deck);
    const state = PioneerDDJ800.decks[deck];

    const pushButton = function(midino, key) {
        PioneerDDJ800.bind(note, midino, function(_channel, _control, value) {
            engine.setValue(group, key, value > 0 ? 1 : 0);
        });
    };
    const toggleButton = function(midino, key) {
        PioneerDDJ800.bindButton(note, midino, function() { PioneerDDJ800.toggle(group, key); });
    };

    // Transport
    toggleButton(0x0B, "play");
    toggleButton(0x47, "play");
    pushButton(0x0C, "cue_default");
    pushButton(0x48, "start");
    PioneerDDJ800.connectLed(group, "play_indicator", note, 0x0B);
    PioneerDDJ800.connectLed(group, "play_indicator", note, 0x47);
    PioneerDDJ800.connectLed(group, "cue_indicator", note, 0x0C);
    PioneerDDJ800.connectLed(group, "cue_indicator", note, 0x48);

    // Tempo. The rate direction preference is honoured by "rate" itself,
    // so the slider is inverted here to keep UI and hardware in sync.
    // rate_physical tells the skin where the slider is (slider BPM). Soft
    // takeover keeps the tempo from jumping when the slider is away from
    // the playing tempo, e.g. after SYNC moved it; the slider has to catch
    // up first. While the deck follows a MASTER, the engine ignores its
    // slider altogether.
    engine.softTakeover(group, "rate", true);
    const tempo = function(value) {
        engine.setValue(group, "rate_physical", 1 - 2 * value);
        engine.setValue(group, "rate", PioneerDDJ800.tempoRate(group, 1 - 2 * value));
    };
    PioneerDDJ800.bindHiRes(cc, 0x00, tempo);
    PioneerDDJ800.bindHiRes(cc, 0x05, tempo);
    toggleButton(0x1A, "keylock");
    PioneerDDJ800.connectLed(group, "keylock", note, 0x1A);
    // TEMPO RANGE steps ±6, ±10, ±16 %, WIDE (the engine owns the list;
    // while synced it widens the range itself when needed).
    pushButton(0x60, "rate_range_next");

    // SYNC: each press turns sync on or off, as in rekordbox ("Sync On/Off").
    toggleButton(0x58, "sync_enabled");
    PioneerDDJ800.connectLed(group, "sync_enabled", note, 0x58);
    // SHIFT + SYNC: MASTER on/off. Makes this deck the tempo master, also
    // while it is stopped; pressing it on the master hands MASTER back to
    // automatic choice. sync_leader: 1 = chosen automatically, 2 = MASTER.
    PioneerDDJ800.bindButton(note, 0x5C, function() {
        const explicitMaster = engine.getValue(group, "sync_leader") === 2;
        engine.setValue(group, "sync_leader", explicitMaster ? 0 : 1);
    });
    PioneerDDJ800.connectLed(group, "sync_leader", note, 0x5C);
    // KEY SYNC (SHIFT + SEMITONE DOWN): on/off; keeps this deck in the key of
    // the master deck. KEY RESET or a semitone change turns it off.
    // KEY SYNC: the engine may refuse (no other deck with a key). Set the
    // LED from its answer, so the deck never shows a state the app has not.
    PioneerDDJ800.bindButton(note, 0x65, function() {
        PioneerDDJ800.toggle(group, "keysync_enabled");
        PioneerDDJ800.setLed(note, 0x65, engine.getValue(group, "keysync_enabled") > 0);
    });
    PioneerDDJ800.connectLed(group, "keysync_enabled", note, 0x65);
    pushButton(0x64, "reset_key");

    // Loops
    PioneerDDJ800.bind(note, 0x10, function(_channel, _control, value) {
        PioneerDDJ800.loopButton(deck, "In", value);
    });
    PioneerDDJ800.bind(note, 0x11, function(_channel, _control, value) {
        PioneerDDJ800.loopButton(deck, "Out", value);
    });
    pushButton(0x14, "beatloop_4_activate");
    pushButton(0x4D, "reloop_toggle");
    // SHIFT + RELOOP/EXIT (0x50) is rekordbox's Active Loop (mark a memory
    // loop active). The engine has no active loop yet, so it is left unbound.
    pushButton(0x12, "loop_halve");
    pushButton(0x13, "loop_double");
    PioneerDDJ800.connectLed(group, "loop_enabled", note, 0x4D);
    PioneerDDJ800.connect(group, "loop_enabled", function(value) {
        // Tells the controller to send 1/2x / 2x instead of cue call.
        PioneerDDJ800.setLed(S.stateNote, 0x04 + deck, value > 0);
        if (!value) {
            state.loopAdjustIn = false;
            state.loopAdjustOut = false;
            PioneerDDJ800.setLed(note, 0x10, false);
            PioneerDDJ800.setLed(note, 0x11, false);
        }
    });

    // Cue / loop call and memory
    PioneerDDJ800.bindButton(note, 0x51, function() { PioneerDDJ800.callCue(deck, -1); });
    PioneerDDJ800.bindButton(note, 0x53, function() { PioneerDDJ800.callCue(deck, 1); });
    PioneerDDJ800.bindButton(note, 0x3D, function() { PioneerDDJ800.memoryCue(deck); });
    PioneerDDJ800.bindButton(note, 0x3E, function() { PioneerDDJ800.deleteCue(deck); });

    // Slip, reverse, vinyl
    toggleButton(0x40, "slip_enabled");
    PioneerDDJ800.connect(group, "slip_enabled", function(value) {
        PioneerDDJ800.setLed(S.stateNote, 0x24 + deck, value > 0);
    });
    // AI-generated (Claude Code). Start of AI-generated text.
    for (const slipKey of ["slip_enabled", "loop_enabled", "reverseroll", "reverse"]) {
        PioneerDDJ800.connect(group, slipKey, function() { PioneerDDJ800.updateSlipLed(deck); });
    }
    // End of AI-generated text.
    PioneerDDJ800.bind(note, 0x15, function(_channel, _control, value) {
        PioneerDDJ800.slipReverse(deck, value > 0);
    });
    PioneerDDJ800.connectLed(group, "reverseroll", note, 0x15);
    toggleButton(0x38, "reverse");
    PioneerDDJ800.connectLed(group, "reverse", note, 0x38);
    PioneerDDJ800.bindButton(note, 0x17, function() {
        state.vinylMode = !state.vinylMode;
        PioneerDDJ800.updateVinylLed(deck);
    });
    // The controller reports its own vinyl state.
    PioneerDDJ800.bind(note, 0x3A, function(_channel, _control, value) {
        state.vinylMode = value > 0;
        PioneerDDJ800.updateVinylLed(deck);
    });

    toggleButton(0x35, "quantize");
    PioneerDDJ800.connectLed(group, "quantize", note, 0x35);

    // Track search: |<< returns to the start, >>| loads the next library row.
    pushButton(0x5E, "start");
    PioneerDDJ800.bindButton(note, 0x5F, function() {
        engine.setValue("[Library]", "MoveDown", 1);
        engine.setValue(group, "LoadSelectedTrack", 1);
    });
    pushButton(0x70, "back");
    pushButton(0x71, "fwd");

    // Beat grid edit states (held while GRID ADJUST / GRID SLIDE is held).
    PioneerDDJ800.bind(note, 0x79, function(_channel, _control, value) {
        state.gridAdjust = value > 0;
        state.gridTicks = 0;
    });
    PioneerDDJ800.bind(note, 0x0A, function(_channel, _control, value) {
        state.gridSlide = value > 0;
        state.gridTicks = 0;
    });

    // Mixer channel
    PioneerDDJ800.bindHiRes(cc, 0x04, function(value) { PioneerDDJ800.setStrip(deck, "trim", value); });
    PioneerDDJ800.bindHiRes(cc, 0x07, function(value) { PioneerDDJ800.setStrip(deck, "eqHigh", value); });
    PioneerDDJ800.bindHiRes(cc, 0x0B, function(value) { PioneerDDJ800.setStrip(deck, "eqMid", value); });
    PioneerDDJ800.bindHiRes(cc, 0x0F, function(value) { PioneerDDJ800.setStrip(deck, "eqLow", value); });
    PioneerDDJ800.bindHiRes(cc, 0x13, function(value) { PioneerDDJ800.setStrip(deck, "fader", value); });
    toggleButton(0x54, "pfl");
    PioneerDDJ800.connectLed(group, "pfl", note, 0x54);
    // AI-generated (Claude Code). Start of AI-generated text.
    // SHIFT + CUE: tap the tempo of this deck (manual p.29). The BPM of the
    // track stays as analysed.
    pushButton(0x68, "tempo_tap");
    // End of AI-generated text.
    PioneerDDJ800.connect(group, "vu_meter", function(value) {
        midi.sendShortMsg(cc, 0x02, Math.round(value * 0x7F));
    });

    // Channel fader start
    PioneerDDJ800.bindButton(note, 0x66, function() { engine.setValue(group, "play", 1); });
    PioneerDDJ800.bindButton(note, 0x52, function() { PioneerDDJ800.faderStartBack(group); });

    // Input select: DECK sends 0x55/0x56, LINE/PHONO sends 0x57 (and 0x46 on CH3/4).
    const setPassthrough = function(enabled) {
        if (PioneerDDJ800.inputSelectPassthrough) {
            engine.setValue(group, "passthrough", enabled ? 1 : 0);
        }
    };
    PioneerDDJ800.bindButton(note, 0x55, function() { setPassthrough(false); });
    PioneerDDJ800.bindButton(note, 0x56, function() { setPassthrough(false); });
    PioneerDDJ800.bindButton(note, 0x57, function() { setPassthrough(true); });
    PioneerDDJ800.bindButton(note, 0x46, function() { setPassthrough(true); });

    // Shift is only tracked for completeness: the controller already sends
    // distinct notes for shifted controls.
    PioneerDDJ800.bind(note, 0x3F, function(_channel, _control, value) {
        state.shift = value > 0;
    });
};

PioneerDDJ800.updateVinylLed = function(deck) {
    const note = PioneerDDJ800.STATUS.deckNote + deck;
    PioneerDDJ800.setLed(note, 0x17, PioneerDDJ800.decks[deck].vinylMode);
};

// LOOP IN / OUT: set the loop point, or while a loop is active toggle jog
// adjustment of that loop point (Pioneer behaviour).
PioneerDDJ800.loopButton = function(deck, which, value) {
    const group = PioneerDDJ800.deckGroup(deck);
    const state = PioneerDDJ800.decks[deck];
    const note = PioneerDDJ800.STATUS.deckNote + deck;
    if (!engine.getValue(group, "loop_enabled")) {
        engine.setValue(group, which === "In" ? "loop_in" : "loop_out", value > 0 ? 1 : 0);
        return;
    }
    if (value === 0) {
        return;
    }
    if (which === "In") {
        state.loopAdjustIn = !state.loopAdjustIn;
        state.loopAdjustOut = false;
    } else {
        state.loopAdjustOut = !state.loopAdjustOut;
        state.loopAdjustIn = false;
    }
    PioneerDDJ800.setLed(note, 0x10, state.loopAdjustIn);
    PioneerDDJ800.setLed(note, 0x11, state.loopAdjustOut);
};


// CALL ◀ / ▶: call the previous / next memory cue or memory loop.
// SLIP REVERSE: reverse with slip while held, and back to normal play after
// 8 beats even if the button stays down.
PioneerDDJ800.slipReverse = function(deck, pressed) {
    const state = PioneerDDJ800.decks[deck];
    const group = PioneerDDJ800.deckGroup(deck);
    if (state.slipReverseTimer) {
        engine.stopTimer(state.slipReverseTimer);
        state.slipReverseTimer = 0;
    }
    engine.setValue(group, "reverseroll", pressed ? 1 : 0);
    const bpm = engine.getValue(group, "bpm");
    if (pressed && bpm > 0) {
        const ms = PioneerDDJ800.slipReverseBeats * 60000 / bpm;
        state.slipReverseTimer = engine.beginTimer(ms, function() {
            state.slipReverseTimer = 0;
            engine.setValue(group, "reverseroll", 0);
        }, true);
    }
};

PioneerDDJ800.callCue = function(deck, direction) {
    const key = direction < 0 ? "memory_cue_prev" : "memory_cue_next";
    engine.setValue(PioneerDDJ800.deckGroup(deck), key, 1);
};

// MEMORY: store the active loop as a memory loop, otherwise the current
// position as a memory cue.
PioneerDDJ800.memoryCue = function(deck) {
    engine.setValue(PioneerDDJ800.deckGroup(deck), "memory_cue_set", 1);
};

// DELETE: delete the memory cue just stored or called.
PioneerDDJ800.deleteCue = function(deck) {
    engine.setValue(PioneerDDJ800.deckGroup(deck), "memory_cue_delete", 1);
};

// AI-generated (Claude Code). Start of AI-generated text.
// The slider position (-1..1) rounded to the nearest step of rekordbox. The
// centre stays 0 and the ends stay -1 and +1; the value never leaves -1..1.
// Without a valid range, the position stays as it is.
PioneerDDJ800.tempoRate = function(group, position) {
    const range = engine.getValue(group, "rateRange");
    if (typeof range !== "number" || !(range > 0) || !isFinite(range)) {
        return position;
    }
    const row = PioneerDDJ800.tempoSteps.find(function(r) {
        return range <= r.maxRange + PioneerDDJ800.tempoRangeEpsilon;
    });
    // The ends stay exact, also when the end is not a multiple of the step.
    if (Math.abs(position) >= 1) {
        return position < 0 ? -1 : 1;
    }
    const percent = position * range * 100;
    const rate = Math.round(percent / row.step) * row.step / (range * 100);
    return Math.min(1, Math.max(-1, rate)) + 0; // no -0
};
// End of AI-generated text.

//
// Jog wheels
//

PioneerDDJ800.initJog = function(deck) {
    const S = PioneerDDJ800.STATUS;
    const note = S.deckNote + deck;
    const cc = S.deckCC + deck;
    const group = PioneerDDJ800.deckGroup(deck);

    const turn = function(_channel, _control, value) {
        PioneerDDJ800.jogTurn(deck, value - 0x40);
    };
    PioneerDDJ800.bind(cc, 0x22, turn); // top, vinyl mode
    PioneerDDJ800.bind(cc, 0x23, turn); // top, CDJ mode
    PioneerDDJ800.bind(cc, 0x21, turn); // side

    // SHIFT + jog slides the beat grid, as in rekordbox.
    const slide = function(_channel, _control, value) {
        PioneerDDJ800.gridTurn(deck, value - 0x40, true);
    };
    PioneerDDJ800.bind(cc, 0x1F, slide); // SHIFT + top
    PioneerDDJ800.bind(cc, 0x26, slide); // SHIFT + side

    // TRACK SEARCH + top: Super Fast Search (manual p.20). The deck should
    // send CC 0x29 while a TRACK SEARCH button is held; not yet confirmed on
    // the deck.
    PioneerDDJ800.bind(cc, 0x29, function(_channel, _control, value) {
        const duration = engine.getValue(group, "duration");
        if (duration > 0) {
            const seconds = (value - 0x40) / PioneerDDJ800.jogResolution * PioneerDDJ800.superFastSearchSecondsPerTurn;
            const position = engine.getValue(group, "playposition") + seconds / duration;
            engine.setValue(group, "playposition", Math.min(1, Math.max(0, position)));
        }
    });

    PioneerDDJ800.bind(note, 0x36, function(_channel, _control, value) {
        PioneerDDJ800.jogTouch(deck, value > 0);
    });
    PioneerDDJ800.bind(note, 0x67, function(_channel, _control, value) {
        // SHIFT + touch slides the grid, it never scratches.
        if (value === 0) {
            engine.scratchDisable(deck + 1);
            engine.setValue(group, "platter_touch", 0);
            // AI-generated (Claude Code). Start of AI-generated text.
            if (PioneerDDJ800.decks[deck].scratching) {
                PioneerDDJ800.decks[deck].scratching = false;
                PioneerDDJ800.updateSlipLed(deck);
            }
            // End of AI-generated text.
        }
    });
};

// Scratch algorithm "Rekordbox" (Preferences > Decks > Platter options): the
// engine's platter ([ChannelN],platter_touch / platter_turn) does the
// scratching, as in rekordbox; "Mixxx" keeps Mixxx's own scratching.
PioneerDDJ800.usesPlatter = function() {
    return engine.getValue("[App]", "scratch_algorithm") === 1;
};

PioneerDDJ800.jogTouch = function(deck, touched) {
    const group = PioneerDDJ800.deckGroup(deck);
    const state = PioneerDDJ800.decks[deck];
    // AI-generated (Claude Code). Start of AI-generated text.
    // A touch while a loop point or the grid is adjusted starts no scratch.
    // A release always goes on, so it ends a scratch that started before.
    if (touched && (state.loopAdjustIn || state.loopAdjustOut || state.gridAdjust || state.gridSlide)) {
        return;
    }
    // End of AI-generated text.
    const scratch = touched && state.vinylMode;
    // AI-generated (Claude Code). Start of AI-generated text.
    if (state.scratching !== scratch) {
        state.scratching = scratch;
        PioneerDDJ800.updateSlipLed(deck);
    }
    // End of AI-generated text.
    if (PioneerDDJ800.usesPlatter()) {
        engine.scratchDisable(deck + 1);
        engine.setValue(group, "platter_touch", scratch ? 1 : 0);
    } else if (scratch) {
        const alpha = 1.0 / 8;
        engine.scratchEnable(deck + 1, PioneerDDJ800.jogResolution, 33 + 1 / 3, alpha, alpha / 32);
    } else {
        engine.scratchDisable(deck + 1);
        engine.setValue(group, "platter_touch", 0);
    }
};

// GRID SLIDE (or SHIFT + jog) moves the beat grid with every tick, nothing
// held back; GRID ADJUST changes its tempo, one step per gridAdjustTicks.
PioneerDDJ800.gridTurn = function(deck, ticks, slide) {
    const group = PioneerDDJ800.deckGroup(deck);
    const state = PioneerDDJ800.decks[deck];
    if (slide) {
        engine.setValue(group, "beats_translate_ms", ticks * PioneerDDJ800.gridSlideMsPerTick);
        return;
    }
    state.gridTicks += ticks;
    while (Math.abs(state.gridTicks) >= PioneerDDJ800.gridAdjustTicks) {
        const forward = state.gridTicks > 0;
        engine.setValue(group, forward ? "beats_adjust_faster" : "beats_adjust_slower", 1);
        state.gridTicks += forward ? -PioneerDDJ800.gridAdjustTicks : PioneerDDJ800.gridAdjustTicks;
    }
};

PioneerDDJ800.jogTurn = function(deck, ticks) {
    const group = PioneerDDJ800.deckGroup(deck);
    const state = PioneerDDJ800.decks[deck];

    if (state.gridSlide || state.gridAdjust) {
        PioneerDDJ800.gridTurn(deck, ticks, state.gridSlide);
        return;
    }

    if (engine.getValue(group, "loop_enabled") && (state.loopAdjustIn || state.loopAdjustOut)) {
        const key = state.loopAdjustIn ? "loop_start_position" : "loop_end_position";
        engine.setValue(group, key,
            engine.getValue(group, key) + ticks * PioneerDDJ800.loopAdjustMultiply);
        return;
    }

    // Every turn goes to the engine's platter, whatever the scratch algorithm,
    // except while Mixxx's own scratch is on: untouched, a playing deck bends
    // with rekordbox's rule (3 % per 1x platter speed) and a paused deck
    // scratches (1.8 s per turn), as in rekordbox. Mixxx's "jog" is far too
    // strong at 6480 ticks per turn.
    if (engine.isScratching(deck + 1)) {
        engine.scratchTick(deck + 1, ticks);
    } else {
        engine.setValue(group, "platter_turn", ticks / PioneerDDJ800.jogResolution);
    }
};

//
// Performance pads
//

PioneerDDJ800.initPads = function(deck) {
    const S = PioneerDDJ800.STATUS;
    const note = S.deckNote + deck;
    const group = PioneerDDJ800.deckGroup(deck);
    const padStatus = S.padNote + deck * 2;
    const shiftPadStatus = padStatus + 1;

    PioneerDDJ800.padModeButtons.forEach(function(midino, mode) {
        PioneerDDJ800.bindButton(note, midino, function() {
            if (mode === PioneerDDJ800.PAD_MODE.keyboard) {
                // SHIFT + HOT CUE: pick the keyboard hot cue again (manual p.53).
                PioneerDDJ800.decks[deck].keyboardCue = 0;
            }
            PioneerDDJ800.selectPadMode(deck, mode);
        });
    });
    for (let mode = 0; mode < 8; mode++) {
        PioneerDDJ800.bindButton(note, PioneerDDJ800.pageLeftButtons[mode], function() {
            PioneerDDJ800.changePage(deck, mode, -1);
        });
        PioneerDDJ800.bindButton(note, PioneerDDJ800.pageRightButtons[mode], function() {
            PioneerDDJ800.changePage(deck, mode, 1);
        });
        PioneerDDJ800.bindButton(note, PioneerDDJ800.shiftPageLeftButtons[mode], function() {
            PioneerDDJ800.changeSamplerBank(deck, -1);
        });
        PioneerDDJ800.bindButton(note, PioneerDDJ800.shiftPageRightButtons[mode], function() {
            PioneerDDJ800.changeSamplerBank(deck, 1);
        });
    }

    for (let midino = 0x00; midino <= 0x7F; midino++) {
        const mode = midino >> 4;
        // The deck pages the hot cue pads itself (PAGE, allowed by the
        // permission flags): page 2 sends 0x08-0x0F = hot cues 9-16.
        const pad = mode === PioneerDDJ800.PAD_MODE.hotCue ? midino & 0x0F : midino & 0x07;
        PioneerDDJ800.bind(padStatus, midino, function(_channel, _control, value) {
            PioneerDDJ800.padPressed(deck, mode, pad, value > 0, false);
        });
        PioneerDDJ800.bind(shiftPadStatus, midino, function(_channel, _control, value) {
            PioneerDDJ800.padPressed(deck, mode, pad, value > 0, true);
        });
    }

    for (let i = 1; i <= PioneerDDJ800.numHotCues; i++) {
        PioneerDDJ800.connect(group, "hotcue_" + i + "_status", function() {
            PioneerDDJ800.refreshPads(deck, PioneerDDJ800.PAD_MODE.hotCue);
            PioneerDDJ800.refreshPads(deck, PioneerDDJ800.PAD_MODE.keyboard);
        });
    }
    PioneerDDJ800.connect(group, "loop_enabled", function() {
        PioneerDDJ800.refreshPads(deck, PioneerDDJ800.PAD_MODE.beatLoop);
    });
    PioneerDDJ800.connect(group, "beatloop_size", function() {
        PioneerDDJ800.refreshPads(deck, PioneerDDJ800.PAD_MODE.beatLoop);
    });
    PioneerDDJ800.connect(group, "pitch", function() {
        PioneerDDJ800.refreshPads(deck, PioneerDDJ800.PAD_MODE.keyShift);
        PioneerDDJ800.refreshPads(deck, PioneerDDJ800.PAD_MODE.keyboard);
    });
    const numSamplers = engine.getValue("[App]", "num_samplers");
    for (let i = 1; i <= numSamplers; i++) {
        const refreshSampler = function() {
            PioneerDDJ800.refreshPads(deck, PioneerDDJ800.PAD_MODE.sampler);
        };
        PioneerDDJ800.connect("[Sampler" + i + "]", "track_loaded", refreshSampler);
        PioneerDDJ800.connect("[Sampler" + i + "]", "play", refreshSampler);
    }
    // AI-generated (Claude Code). Start of AI-generated text.
    // Pad FX lights follow the engine's padK_active of the bank and page shown.
    const padFx = PioneerDDJ800.padFxGroup(deck);
    const refreshPadFx = function() {
        PioneerDDJ800.refreshPads(deck, PioneerDDJ800.PAD_MODE.padFx1);
        PioneerDDJ800.refreshPads(deck, PioneerDDJ800.PAD_MODE.padFx2);
    };
    for (let k = 1; k <= 8; k++) {
        PioneerDDJ800.connect(padFx, "pad" + k + "_active", refreshPadFx);
    }
    PioneerDDJ800.connect(padFx, "bank", refreshPadFx);
    PioneerDDJ800.connect(padFx, "page", refreshPadFx);
    // End of AI-generated text.
};

// AI-generated (Claude Code). Start of AI-generated text.
PioneerDDJ800.padFxGroup = function(deck) {
    return "[PadFX_" + PioneerDDJ800.deckGroup(deck) + "]";
};

PioneerDDJ800.setIfChanged = function(group, key, value) {
    if (engine.getValue(group, key) !== value) {
        engine.setValue(group, key, value);
    }
};

// Decks with a Pad FX pad held now.
PioneerDDJ800.padFxHeldDecks = function() {
    const held = [];
    for (let deck = 0; deck < PioneerDDJ800.numDecks; deck++) {
        const pads = PioneerDDJ800.decks[deck].heldPads;
        if (Object.keys(pads).some(function(pad) { return pads[pad][0] === PioneerDDJ800.padFxGroup(deck); })) {
            held.push(deck);
        }
    }
    return held;
};

// BEAT < / > (direction -1 / 1): while a Pad FX pad is held, step the beat
// of the held pads of those decks. Returns false when no pad is held.
PioneerDDJ800.padFxBeat = function(direction) {
    const decks = PioneerDDJ800.padFxHeldDecks();
    const key = direction > 0 ? "beat_up" : "beat_down";
    for (const deck of decks) {
        engine.setValue(PioneerDDJ800.padFxGroup(deck), key, 1);
        engine.setValue(PioneerDDJ800.padFxGroup(deck), key, 0);
    }
    return decks.length > 0;
};
// End of AI-generated text.

PioneerDDJ800.selectPadMode = function(deck, mode) {
    const note = PioneerDDJ800.STATUS.deckNote + deck;
    PioneerDDJ800.releaseHeldPads(deck);
    PioneerDDJ800.decks[deck].padMode = mode;
    // AI-generated (Claude Code). Start of AI-generated text.
    // PAD FX1 shows bank 1, SHIFT + PAD FX1 bank 2 (manual p.48-49).
    if (mode === PioneerDDJ800.PAD_MODE.padFx1 || mode === PioneerDDJ800.PAD_MODE.padFx2) {
        PioneerDDJ800.setIfChanged(PioneerDDJ800.padFxGroup(deck), "bank",
            mode === PioneerDDJ800.PAD_MODE.padFx1 ? 1 : 2);
    }
    // End of AI-generated text.
    PioneerDDJ800.stopPadBlinks(deck);
    PioneerDDJ800.padModeButtons.forEach(function(midino, buttonMode) {
        PioneerDDJ800.setLed(note, midino, buttonMode === mode);
    });
    PioneerDDJ800.refreshPads(deck, mode);
};

PioneerDDJ800.changePage = function(deck, mode, direction) {
    const state = PioneerDDJ800.decks[deck];
    const group = PioneerDDJ800.deckGroup(deck);
    const factor = direction > 0 ? 2 : 0.5;
    const clamp = function(value, min, max) { return Math.min(max, Math.max(min, value)); };
    switch (mode) {
    case PioneerDDJ800.PAD_MODE.hotCue:
        // rekordbox: PAGE DOWN / UP. The deck switches between hot cues
        // A-H and I-P by itself and sends the other pad notes.
        break;
    case PioneerDDJ800.PAD_MODE.padFx1:
    case PioneerDDJ800.PAD_MODE.padFx2:
        // AI-generated (Claude Code). Start of AI-generated text.
        // PAGE < shows effects A-H (Q-X), PAGE > effects I-P (Y-AF) (manual p.49).
        PioneerDDJ800.setIfChanged(PioneerDDJ800.padFxGroup(deck), "page", direction > 0 ? 2 : 1);
        // End of AI-generated text.
        break;
    case PioneerDDJ800.PAD_MODE.beatJump:
        state.beatJumpScale = clamp(state.beatJumpScale * factor, 1 / 16, 16);
        break;
    case PioneerDDJ800.PAD_MODE.sampler:
        PioneerDDJ800.changeSamplerBank(deck, direction);
        break;
    case PioneerDDJ800.PAD_MODE.keyboard:
        state.keyboardBase = clamp(state.keyboardBase + direction * 8, -16, 8);
        break;
    case PioneerDDJ800.PAD_MODE.beatLoop:
        state.beatLoopScale = clamp(state.beatLoopScale * factor,
            PioneerDDJ800.beatLoopScaleMin, PioneerDDJ800.beatLoopScaleMax);
        break;
    case PioneerDDJ800.PAD_MODE.keyShift:
        state.keyShiftBase = clamp(state.keyShiftBase + direction * 8, -16, 8);
        break;
    }
    PioneerDDJ800.refreshPads(deck, mode);
};

// AI-generated (Claude Code). Start of AI-generated text.
// As in rekordbox, one bank of 16 slots serves the whole controller. The
// pads of the left decks (1, 3) are slots 1-8 of the bank and the pads of
// the right decks (2, 4) are slots 9-16. The deck argument is only the
// source of the button push.
PioneerDDJ800.samplerBanks = function() {
    return Math.max(1, Math.floor(engine.getValue("[App]", "num_samplers") / 16));
};

// The bank in use. The sampler count can fall after a bank change, so the
// stored bank can point past the last bank; this wraps it without a write.
PioneerDDJ800.validSamplerBank = function() {
    return PioneerDDJ800.samplerBank % PioneerDDJ800.samplerBanks();
};

PioneerDDJ800.changeSamplerBank = function(_deck, direction) {
    const banks = PioneerDDJ800.samplerBanks();
    PioneerDDJ800.samplerBank = (PioneerDDJ800.validSamplerBank() + direction + banks) % banks;
    for (let d = 0; d < PioneerDDJ800.numDecks; d++) {
        PioneerDDJ800.refreshPads(d, PioneerDDJ800.PAD_MODE.sampler);
    }
};

// Group of the sampler slot of a pad, or null when that slot does not exist.
PioneerDDJ800.samplerGroup = function(deck, pad) {
    const slot = PioneerDDJ800.validSamplerBank() * 16 + (deck % 2) * 8 + pad + 1;
    return slot <= engine.getValue("[App]", "num_samplers") ? "[Sampler" + slot + "]" : null;
};
// End of AI-generated text.

PioneerDDJ800.padPressed = function(deck, mode, pad, pressed, shift) {
    const M = PioneerDDJ800.PAD_MODE;
    const group = PioneerDDJ800.deckGroup(deck);
    const state = PioneerDDJ800.decks[deck];

    // The note encodes the controller's pad mode, so follow it if the mode
    // buttons were pressed before Mixxx started.
    if (pressed && state.padMode !== mode) {
        PioneerDDJ800.selectPadMode(deck, mode);
    }
    // AI-generated (Claude Code). Start of AI-generated text.
    // The release of a held pad goes to the control that its press pushed.
    if (!pressed && PioneerDDJ800.releasePad(deck, pad)) {
        return;
    }
    // End of AI-generated text.

    switch (mode) {
    case M.hotCue:
        engine.setValue(group, "hotcue_" + (pad + 1) + (shift ? "_clear" : "_activate"), pressed ? 1 : 0);
        break;
    case M.padFx1:
    case M.padFx2:
        // AI-generated (Claude Code). Start of AI-generated text.
        // Pad FX (manual p.48-50): the pad's effect plays while it is held.
        // The engine latches the effect of the bank and page at the press.
        // SHIFT + pad acts as the pad (rekordbox is not known). The release
        // comes through releasePad.
        if (pressed) {
            PioneerDDJ800.holdPad(deck, pad, PioneerDDJ800.padFxGroup(deck), "pad" + (pad + 1));
        }
        // End of AI-generated text.
        break;
    case M.beatJump:
        if (pressed) {
            const size = PioneerDDJ800.beatJumpSizes[pad] * state.beatJumpScale;
            // AI-generated (Claude Code). Start of AI-generated text.
            // The screen shows beatjump_size: set it to the size of the pad.
            if (engine.getValue(group, "beatjump_size") !== size) {
                engine.setValue(group, "beatjump_size", size);
            }
            // End of AI-generated text.
            engine.setValue(group, "beatjump", pad % 2 === 0 ? -size : size);
        }
        break;
    case M.sampler: {
        // AI-generated (Claude Code). Start of AI-generated text.
        // A pad on a loaded slot pushes sampler_pad while it is held: the
        // engine plays the slot from the start, and with the gate on the
        // release stops it. SHIFT + pad stops a slot that plays, or loads the
        // selected track into an empty slot. It never overwrites a loaded slot.
        if (!pressed) {
            break;
        }
        const sampler = PioneerDDJ800.samplerGroup(deck, pad);
        if (sampler === null) {
            break;
        }
        const loaded = engine.getValue(sampler, "track_loaded") > 0;
        if (!shift) {
            if (loaded) {
                PioneerDDJ800.holdPad(deck, pad, sampler, "sampler_pad");
            }
        } else if (!loaded) {
            engine.setValue(sampler, "LoadSelectedTrack", 1);
        } else if (engine.getValue(sampler, "play") > 0) {
            engine.setValue(sampler, "cue_gotoandstop", 1);
        }
        // End of AI-generated text.
        break;
    }
    case M.keyboard:
        if (!state.keyboardCue) {
            // The first pad picks the hot cue to play; with no hot cue
            // there, the current position becomes one (manual p.53).
            if (pressed && !shift) {
                state.keyboardCue = pad + 1;
                // AI-generated (Claude Code). Start of AI-generated text.
                // A.HOT CUE off keeps the track's hot cues off the pads (status
                // 0). Show them first, so that a stored cue is not set again.
                engine.setValue(group, "hotcues_load", 1);
                engine.setValue(group, "hotcues_load", 0);
                // End of AI-generated text.
                if (!engine.getValue(group, "hotcue_" + state.keyboardCue + "_status")) {
                    engine.setValue(group, "hotcue_" + state.keyboardCue + "_set", 1);
                }
                PioneerDDJ800.refreshPads(deck, mode);
            }
            break;
        }
        if (pressed) {
            if (shift) {
                engine.setValue(group, "reset_key", 1);
            } else {
                engine.setValue(group, "pitch", state.keyboardBase + PioneerDDJ800.keyboardSemitones[pad]);
                engine.setValue(group, "hotcue_" + state.keyboardCue + "_activate", 1);
            }
        } else {
            engine.setValue(group, "hotcue_" + state.keyboardCue + "_activate", 0);
        }
        break;
    case M.beatLoop:
        // AI-generated (Claude Code). Start of AI-generated text.
        // SHIFT + pad has no function (rekordbox 6).
        // End of AI-generated text.
        if (pressed && !shift) {
            // Starts a loop of this size, or ends it when it is the active one.
            const size = PioneerDDJ800.beatLoopSizes[pad] * state.beatLoopScale;
            engine.setValue(group, "beatloop_" + size + "_toggle", 1);
        }
        break;
    case M.keyShift:
        if (pressed) {
            if (shift) {
                engine.setValue(group, "reset_key", 1);
            } else {
                engine.setValue(group, "pitch", state.keyShiftBase + PioneerDDJ800.keyShiftSemitones[pad]);
            }
        }
        break;
    }
};

// AI-generated (Claude Code). Start of AI-generated text.
// Momentary pad controls (sampler_pad, Pad FX). A held pad remembers the
// control that its press pushed, so its release reaches that control also
// after a bank or page change. A pad mode change, a side change and shutdown
// release every held pad of the deck at once, because the finger-up message
// can then come in another mode or on the channel of the other deck.
PioneerDDJ800.holdPad = function(deck, pad, group, key) {
    PioneerDDJ800.releasePad(deck, pad);
    engine.setValue(group, key, 1);
    PioneerDDJ800.decks[deck].heldPads[pad] = [group, key];
};

// Returns true when the pad was held.
PioneerDDJ800.releasePad = function(deck, pad) {
    const state = PioneerDDJ800.decks[deck];
    const held = state && state.heldPads[pad];
    if (!held) {
        return false;
    }
    delete state.heldPads[pad];
    engine.setValue(held[0], held[1], 0);
    return true;
};

PioneerDDJ800.releaseHeldPads = function(deck) {
    const state = PioneerDDJ800.decks[deck];
    if (!state) {
        return;
    }
    for (const pad of Object.keys(state.heldPads)) {
        PioneerDDJ800.releasePad(deck, Number(pad));
    }
};
// End of AI-generated text.

PioneerDDJ800.setPadLed = function(deck, mode, pad, on) {
    const status = PioneerDDJ800.STATUS.padNote + deck * 2;
    const midino = mode * 0x10 + pad;
    PioneerDDJ800.setLed(status, midino, on);
    PioneerDDJ800.setLed(status + 1, midino, on);
    // AI-generated (Claude Code). Start of AI-generated text.
    // Outside hot cue mode, page 2 of the pads sends the note + 8 and the
    // script folds it onto pads 1-8 (initPads): light that note too.
    if (mode !== PioneerDDJ800.PAD_MODE.hotCue) {
        PioneerDDJ800.setLed(status, midino + 8, on);
        PioneerDDJ800.setLed(status + 1, midino + 8, on);
    }
    // End of AI-generated text.
};

PioneerDDJ800.refreshPads = function(deck, mode) {
    const M = PioneerDDJ800.PAD_MODE;
    const state = PioneerDDJ800.decks[deck];
    const group = PioneerDDJ800.deckGroup(deck);
    if (state.padMode !== mode) {
        return;
    }
    // Hot cue LEDs go out for both pages; the deck shows the page it is on.
    const numPads = mode === M.hotCue ? PioneerDDJ800.numHotCues : 8;
    for (let pad = 0; pad < numPads; pad++) {
        let on = false;
        switch (mode) {
        case M.hotCue:
            on = engine.getValue(group, "hotcue_" + (pad + 1) + "_status") > 0;
            break;
        case M.beatJump:
            on = true;
            break;
        // AI-generated (Claude Code). Start of AI-generated text.
        case M.padFx1:
        case M.padFx2:
            on = engine.getValue(PioneerDDJ800.padFxGroup(deck), "pad" + (pad + 1) + "_active") > 0;
            break;
        // End of AI-generated text.
        case M.sampler: {
            // AI-generated (Claude Code). Start of AI-generated text.
            // Empty: off. Loaded: lit. Playing: flashing (Mix Two's choice).
            const sampler = PioneerDDJ800.samplerGroup(deck, pad);
            if (sampler !== null && engine.getValue(sampler, "track_loaded") > 0) {
                on = engine.getValue(sampler, "play") > 0 ? PioneerDDJ800.BLINK : true;
            }
            // End of AI-generated text.
            break;
        }
        case M.keyboard:
            // Before a hot cue is picked, show which pads have one.
            on = state.keyboardCue ?
                engine.getValue(group, "pitch") === state.keyboardBase + PioneerDDJ800.keyboardSemitones[pad] :
                engine.getValue(group, "hotcue_" + (pad + 1) + "_status") > 0;
            break;
        case M.beatLoop:
            on = engine.getValue(group, "loop_enabled") > 0 &&
                engine.getValue(group, "beatloop_size") === PioneerDDJ800.beatLoopSizes[pad] * state.beatLoopScale;
            break;
        case M.keyShift:
            on = engine.getValue(group, "pitch") === state.keyShiftBase + PioneerDDJ800.keyShiftSemitones[pad];
            break;
        }
        PioneerDDJ800.setPadLed(deck, mode, pad, on);
    }
};

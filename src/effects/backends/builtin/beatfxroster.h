#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the 34 BEAT FX of the rekordbox 6 selector, in its order, with
// the rekordbox names and the position of the 14 that the DDJ-800 BEAT FX
// SELECT switch has. One table for the names, the identity load
// (`beatfx_select`) and the step labels. An entry whose effect is not built
// (yet) selects nothing.

#include <QString>
#include <array>
#include <cmath>

#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/backends/effectsbackendmanager.h"
#include "util/fpclassify.h"

namespace beatfx {

struct RosterEntry {
    const char* id;
    const char* name;
    // 1-14 on the DDJ-800 BEAT FX SELECT switch, 0 = not on it.
    int ddj800Position;
};

// The number of an entry is its index + 1.
constexpr std::array<RosterEntry, 34> kRoster = {{
        {"org.mixtwo.beatfx.delay", "DELAY", 0},
        {"org.mixtwo.beatfx.echo", "ECHO", 2},
        {"org.mixtwo.beatfx.pingpong", "PING PONG", 0},
        {"org.mixtwo.beatfx.spiral", "SPIRAL", 4},
        {"org.mixtwo.beatfx.reverb", "REVERB", 5},
        {"org.mixtwo.beatfx.trans", "TRANS", 6},
        {"org.mixtwo.beatfx.filter", "FILTER", 0},
        {"org.mixtwo.beatfx.flanger", "FLANGER", 8},
        {"org.mixtwo.beatfx.phaser", "PHASER", 9},
        {"org.mixtwo.beatfx.pitch", "PITCH", 10},
        {"org.mixtwo.beatfx.sliproll", "SLIP ROLL", 11},
        {"org.mixtwo.beatfx.roll", "ROLL", 12},
        {"org.mixtwo.beatfx.vinylbrake", "VINYL BRAKE", 0},
        {"org.mixtwo.beatfx.helix", "HELIX", 0},
        {"org.mixtwo.beatfx.mtdelay", "MT DELAY", 3},
        {"org.mixtwo.beatfx.upecho", "UP ECHO", 0},
        {"org.mixtwo.beatfx.downecho", "DOWN ECHO", 0},
        {"org.mixtwo.beatfx.revdelay", "REV DELAY", 0},
        {"org.mixtwo.beatfx.robot", "ROBOT", 0},
        {"org.mixtwo.beatfx.revroll", "REV ROLL", 0},
        {"org.mixtwo.beatfx.enigmajet", "ENIGMA JET", 7},
        {"org.mixtwo.beatfx.mobiussaw", "MOBIUS SAW", 13},
        {"org.mixtwo.beatfx.mobiustri", "MOBIUS TRI", 14},
        {"org.mixtwo.beatfx.lowcutecho", "LOW CUT ECHO", 1},
        {"org.mixtwo.beatfx.bpfecho", "BPF ECHO", 0},
        {"org.mixtwo.beatfx.noise", "NOISE", 0},
        {"org.mixtwo.beatfx.spiralup", "SPIRAL UP", 0},
        {"org.mixtwo.beatfx.reverbup", "REVERB UP", 0},
        {"org.mixtwo.beatfx.hpfecho", "HPF ECHO", 0},
        {"org.mixtwo.beatfx.lpfecho", "LPF ECHO", 0},
        {"org.mixtwo.beatfx.crushecho", "CRUSH ECHO", 0},
        {"org.mixtwo.beatfx.spiraldown", "SPIRAL DOWN", 0},
        {"org.mixtwo.beatfx.reverbdown", "REVERB DOWN", 0},
        {"org.mixtwo.beatfx.stretch", "STRETCH", 0},
}};

/// The id of roster number `number` (1-34), or an empty string.
inline QString rosterId(int number) {
    if (number < 1 || number > static_cast<int>(kRoster.size())) {
        return QString();
    }
    return QString::fromLatin1(kRoster[number - 1].id);
}

/// The roster number (1-34) of an effect id, or 0 if it is not a BEAT FX.
inline int rosterNumber(const QString& id) {
    for (std::size_t i = 0; i < kRoster.size(); ++i) {
        if (id == QLatin1String(kRoster[i].id)) {
            return static_cast<int>(i) + 1;
        }
    }
    return 0;
}

/// The rekordbox name of an effect id, or an empty string.
inline QString rosterName(const QString& id) {
    const int number = rosterNumber(id);
    return number > 0 ? QString::fromLatin1(kRoster[number - 1].name) : QString();
}

/// The roster number of DDJ-800 BEAT FX SELECT position 1-14, or 0.
inline int ddj800RosterNumber(int position) {
    for (std::size_t i = 0; i < kRoster.size(); ++i) {
        if (kRoster[i].ddj800Position == position && position > 0) {
            return static_cast<int>(i) + 1;
        }
    }
    return 0;
}

/// The effect that `beatfx_select` = `value` loads: the built-in effect of
/// that roster number, found by its id, whether the visible effects list
/// shows it or not. Null for a value outside 1-34 or an effect that is not
/// built; then the selection changes nothing.
inline EffectManifestPointer beatFxSelectManifest(
        double value, const EffectsBackendManagerPointer& pBackendManager) {
    if (!pBackendManager || !util_isfinite(value)) {
        return EffectManifestPointer();
    }
    const QString id = rosterId(static_cast<int>(std::lround(value)));
    if (id.isEmpty()) {
        return EffectManifestPointer();
    }
    return pBackendManager->getManifest(id, EffectBackendType::BuiltIn);
}

/// The label of step `index` of the beat parameter of effect `id`, as the
/// screen shows it. REVERB shows its extent (1 to 100 %), PITCH its pitch
/// (-50 to +100 %), all others the beats ("1/16", "1", "-4", "64"). Empty
/// for an index out of range.
inline QString stepLabel(const QString& id, int index) {
    // The nine REVERB steps, linear from 1 to 100 % (Mix Two's choice: the
    // rekordbox values are not known).
    static constexpr std::array<int, 9> kReverbPercent = {1, 13, 25, 38, 50, 63, 75, 88, 100};
    // The nine PITCH steps (the values of the PITCH effect).
    static constexpr std::array<double, 9> kPitchPercent = {
            -50, -37.5, -25, -12.5, 0, 25, 50, 75, 100};
    if (id == QLatin1String("org.mixtwo.beatfx.reverb")) {
        if (index < 0 || index >= static_cast<int>(kReverbPercent.size())) {
            return QString();
        }
        return QString::number(kReverbPercent[index]) + QStringLiteral(" %");
    }
    if (id == QLatin1String("org.mixtwo.beatfx.pitch")) {
        if (index < 0 || index >= static_cast<int>(kPitchPercent.size())) {
            return QString();
        }
        const double percent = kPitchPercent[index];
        return (percent > 0 ? QStringLiteral("+") : QString()) +
                QString::number(percent) + QStringLiteral(" %");
    }
    int steps = static_cast<int>(kBeatFractions.size());
    if (id == QLatin1String("org.mixtwo.beatfx.flanger") ||
            id == QLatin1String("org.mixtwo.beatfx.phaser") ||
            id == QLatin1String("org.mixtwo.beatfx.filter")) {
        steps = static_cast<int>(kWideBeatFractions.size());
    } else if (id == QLatin1String("org.mixtwo.beatfx.enigmajet") ||
            id == QLatin1String("org.mixtwo.beatfx.mobiussaw") ||
            id == QLatin1String("org.mixtwo.beatfx.mobiustri")) {
        steps = static_cast<int>(kSignedBeats.size());
    }
    double beats = 0;
    if (!beatStepValue(steps, index, &beats)) {
        return QString();
    }
    return beatLabel(beats);
}

} // namespace beatfx
// End of AI-generated text.

#pragma once

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the PAD FX vocabulary and the provisional preset table
// (rekordbox 6 manual p.166-168: 2 banks of 16 presets, each an effect
// with a beat and a level; Release FX presets may be HOLD ON). The
// rekordbox factory presets are not known, so the table is Mix Two's
// choice until the owner's screenshot.

#include <QString>
#include <array>

namespace padfx {

/// The effect of a preset. Saved: append only.
enum Type : int {
    kNone = 0,
    kRoll = 1,
    kSlipRoll = 2,
    kEcho = 3,
    kPingPong = 4,
    kSpiral = 5,
    kReverb = 6,
    kTrans = 7,
    kFlanger = 8,
    kPhaser = 9,
    kHpf = 10,
    kLpf = 11,
    kNoise = 12,
    kReleaseEcho = 13,
    kReleaseVinylBrake = 14,
    kReleaseBackspin = 15,
};
constexpr int kNumTypes = 16;
/// The types that the host plays with an effect of its own (1 to 12).
constexpr int kFirstEffectType = kRoll;
constexpr int kLastEffectType = kNoise;

inline bool isEffectType(int type) {
    return type >= kFirstEffectType && type <= kLastEffectType;
}
inline bool isReleaseType(int type) {
    return type >= kReleaseEcho && type <= kReleaseBackspin;
}
/// The host's release command of a release type: 1 ECHO, 2 VINYL BRAKE,
/// 3 BACKSPIN.
inline int releaseCommand(int type) {
    return type - kReleaseEcho + 1;
}

constexpr int kNumBanks = 2;
constexpr int kPresetsPerBank = 16;
constexpr int kNumPresets = kNumBanks * kPresetsPerBank;
constexpr int kPadsPerPage = 8;
constexpr int kNumPages = 2;

/// `beat` is the step of the effect's own BEAT list (0 = 1/16 beat, 4 = 1
/// beat, 8 = 16 beats for the 9-step list); `level` is LEVEL/DEPTH 0..1.
struct Preset {
    int type;
    int beat;
    double level;
};

/// Preset index: bank 1 pad 1 = 0, bank 2 pad 16 = 31.
inline int presetIndex(int bank, int page, int pad) {
    return (bank - 1) * kPresetsPerBank + (page - 1) * kPadsPerPage + (pad - 1);
}

/// The item name of a table control in [PadFX], such as bank1_pad9_type.
inline QString tableItem(int preset, const QString& what) {
    return QStringLiteral("bank%1_pad%2_%3")
            .arg(QString::number(preset / kPresetsPerBank + 1),
                    QString::number(preset % kPresetsPerBank + 1),
                    what);
}

// Choice: the provisional table. Bank 1, page 1: ROLL 1/16 to 8 beats (as
// PAD FX1 on the DDJ-800 before). Bank 1, page 2: ECHO 1/2 and 1, SPIRAL
// 1/2, REVERB 1, TRANS 1/4, FLANGER 16, then the Release FX VINYL BRAKE and
// BACKSPIN (1 beat). Bank 2, page 1: HPF, LPF, NOISE, PHASER 16, SLIP ROLL
// 1/4 and 1/2, PING PONG 1/2, Release FX ECHO 1; page 2 repeats page 1.
inline const std::array<Preset, kNumPresets>& defaultTable() {
    static const std::array<Preset, kNumPresets> kTable = {{
            {kRoll, 0, 1.0},
            {kRoll, 1, 1.0},
            {kRoll, 2, 1.0},
            {kRoll, 3, 1.0},
            {kRoll, 4, 1.0},
            {kRoll, 5, 1.0},
            {kRoll, 6, 1.0},
            {kRoll, 7, 1.0},
            {kEcho, 3, 1.0},
            {kEcho, 4, 1.0},
            {kSpiral, 3, 1.0},
            {kReverb, 4, 1.0},
            {kTrans, 2, 1.0},
            {kFlanger, 8, 1.0},
            {kReleaseVinylBrake, 4, 1.0},
            {kReleaseBackspin, 4, 1.0},
            {kHpf, 4, 0.8},
            {kLpf, 4, 0.8},
            {kNoise, 4, 0.6},
            {kPhaser, 8, 1.0},
            {kSlipRoll, 2, 1.0},
            {kSlipRoll, 3, 1.0},
            {kPingPong, 3, 1.0},
            {kReleaseEcho, 4, 1.0},
            {kHpf, 4, 0.8},
            {kLpf, 4, 0.8},
            {kNoise, 4, 0.6},
            {kPhaser, 8, 1.0},
            {kSlipRoll, 2, 1.0},
            {kSlipRoll, 3, 1.0},
            {kPingPong, 3, 1.0},
            {kReleaseEcho, 4, 1.0},
    }};
    return kTable;
}

} // namespace padfx
// End of AI-generated text.

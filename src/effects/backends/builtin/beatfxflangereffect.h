#pragma once

// Mix Two: BEAT FX FLANGER and PHASER (DDJ-800 manual p.71): one sweep
// cycle per BEAT fraction (1/16 to 64 beats), in step with the beat grid for
// a cycle of one beat or less. LEVEL/DEPTH: all the
// way counterclockwise is the original sound only; clockwise stresses the
// effect. The sweep phase is shared code; FLANGER sweeps a short delay,
// PHASER a chain of all-pass stages.

#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/backends/builtin/beatfxdsp.h"
#include "util/class.h"

class BeatFxSweepState : public EffectState {
  public:
    static constexpr int kPhaserStages = 6;

    explicit BeatFxSweepState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        audioParametersChanged(engineParameters);
    }
    void audioParametersChanged(const mixxx::EngineParameters& engineParameters) {
        line.resize(engineParameters, 0.05);
        clear();
    }
    void clear() {
        line.clear();
        phase = 0;
        prevDepth = 0;
        feedbackL = feedbackR = 0;
        for (auto& s : apL) {
            s = 0;
        }
        for (auto& s : apR) {
            s = 0;
        }
        // AI-generated (Claude Code). Start of AI-generated text.
        delaySlew.clear();
        cornerSlew.clear();
        // End of AI-generated text.
    }

    beatfx::DelayLine line;
    double phase; // 0..1 within the sweep cycle
    CSAMPLE_GAIN prevDepth;
    CSAMPLE feedbackL, feedbackR;
    std::array<CSAMPLE, kPhaserStages> apL, apR;
    // AI-generated (Claude Code). Start of AI-generated text.
    // A new BEAT value moves the sweep phase at once: these limit how fast the
    // FLANGER delay and the PHASER corner may move, so the jump does not
    // click. The sweep itself is slower than the limits.
    beatfx::SlewLimiter delaySlew;
    beatfx::SlewLimiter cornerSlew;
    // End of AI-generated text.
};

// AI-generated (Claude Code). Start of AI-generated text.
// Sweep phase (0..1) at the buffer start. With a beat grid and a cycle of
// one beat or less, the phase follows the grid (as TRANS). The grid gives
// only the position inside one beat, so for a cycle of more than one beat it
// would restart the sweep at every beat: those cycles, and a missing grid,
// use the free-running phase.
inline double beatFxSweepPhase(double freePhase,
        const GroupFeatureState& groupFeatures,
        double fraction,
        double sampleRate,
        int frames) {
    if (fraction <= 1.0 && groupFeatures.beat_fraction_buffer_end.has_value() &&
            groupFeatures.beat_length.has_value()) {
        const double beatFrames = groupFeatures.beat_length->seconds * sampleRate;
        double beatPhase = *groupFeatures.beat_fraction_buffer_end - frames / beatFrames;
        beatPhase -= std::floor(beatPhase);
        const double p = beatPhase / fraction;
        return p - std::floor(p);
    }
    return freePhase;
}
// End of AI-generated text.

template<bool Phaser>
class BeatFxSweepEffect : public EffectProcessorImpl<BeatFxSweepState> {
  public:
    BeatFxSweepEffect() = default;
    ~BeatFxSweepEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(BeatFxSweepState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    QString debugString() const {
        return getId();
    }

    EngineEffectParameterPointer m_pBeat;
    EngineEffectParameterPointer m_pDepth;

    DISALLOW_COPY_AND_ASSIGN(BeatFxSweepEffect);
};

using BeatFxFlanger = BeatFxSweepEffect<false>;
using BeatFxPhaser = BeatFxSweepEffect<true>;

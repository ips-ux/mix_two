#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: BEAT FX NOISE (not the SOUND COLOR FX NOISE). rekordbox has this
// name, but no manual describes it, so the sound is Mix Two's choice until
// it is compared with a rekordbox recording: white noise through a
// band-pass (Q 1.5) whose centre rises from 500 Hz to 10 kHz across each
// BEAT fraction (1/16 to 16 beats, in step with the beat grid up to one
// beat), added to the sound. A high-pass was tried first: on white noise it
// changes the sound too little. LEVEL/DEPTH is the noise level (up to 0.25
// before the filter). The noise is the same on both channels.

#include <cstdint>

#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/backends/builtin/beatfxdsp.h"
#include "util/class.h"

class BeatFxNoiseState : public EffectState {
  public:
    explicit BeatFxNoiseState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        clear();
    }
    void clear() {
        svf.clear();
        phase = 0;
        prevLevel = 0;
        seed = 0x9E3779B9u;
    }

    beatfx::Svf svf;
    double phase;
    CSAMPLE_GAIN prevLevel;
    uint32_t seed;
};

class BeatFxNoiseEffect : public EffectProcessorImpl<BeatFxNoiseState> {
  public:
    BeatFxNoiseEffect() = default;
    ~BeatFxNoiseEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(BeatFxNoiseState* pState,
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

    DISALLOW_COPY_AND_ASSIGN(BeatFxNoiseEffect);
};
// End of AI-generated text.

#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: BEAT FX FILTER and HELIX.
//
// FILTER (DJM-900NXS2 manual p.16: the filter frequency moves in a cycle of
// 1/16 to 64 beats; LEVEL/DEPTH sets the effect). Mix Two's choices: a
// low-pass (Q 0.9) whose cutoff sweeps on a log scale with a triangle, one
// cycle per BEAT fraction, in step with the beat grid for a cycle of one beat
// or less. The top of the sweep is 12 kHz, the bottom 12 kHz * (150 / 12000)
// ^ DEPTH, so more DEPTH sweeps deeper. LEVEL/DEPTH all the way
// counterclockwise is the original sound.
//
// HELIX (DJM-900NXS2 manual p.17: the sound at ON repeats at the BEAT
// fraction, 1/16 to 16 beats; LEVEL/DEPTH sets how much new sound overlays
// the repeats; all the way clockwise freezes them). Mix Two's choices: a
// delay line of the beat length; the first beat fraction after ON records
// the input; then the line gets input * (1 - DEPTH) plus its own output *
// DEPTH; from DEPTH 0.98 on the loop is frozen (no new input, no loss). The
// engine adds the original sound.

#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/backends/builtin/beatfxdsp.h"
#include "util/class.h"

class BeatFxFilterState : public EffectState {
  public:
    explicit BeatFxFilterState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        clear();
    }
    void clear() {
        svf.clear();
        cutoffSlew.clear();
        phase = 0;
        prevMix = 0;
    }

    beatfx::Svf svf;
    beatfx::SlewLimiter cutoffSlew;
    double phase;
    CSAMPLE_GAIN prevMix;
};

class BeatFxFilterEffect : public EffectProcessorImpl<BeatFxFilterState> {
  public:
    BeatFxFilterEffect() = default;
    ~BeatFxFilterEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(BeatFxFilterState* pState,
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

    DISALLOW_COPY_AND_ASSIGN(BeatFxFilterEffect);
};

class BeatFxHelixState : public EffectState {
  public:
    static constexpr double kMaxSeconds = 8.0;

    explicit BeatFxHelixState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        audioParametersChanged(engineParameters);
    }
    void audioParametersChanged(const mixxx::EngineParameters& engineParameters) {
        line.resize(engineParameters, kMaxSeconds);
        clear();
    }
    void clear() {
        line.clear();
        tap.clear();
        prevOverlay = 0;
        prevWet = 0;
        filled = 0;
    }

    beatfx::DelayLine line;
    beatfx::TapCrossfader tap;
    CSAMPLE_GAIN prevOverlay;
    CSAMPLE_GAIN prevWet;
    // Frames recorded since ON, up to one loop.
    int filled;
};

class BeatFxHelixEffect : public EffectProcessorImpl<BeatFxHelixState> {
  public:
    BeatFxHelixEffect() = default;
    ~BeatFxHelixEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(BeatFxHelixState* pState,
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

    DISALLOW_COPY_AND_ASSIGN(BeatFxHelixEffect);
};
// End of AI-generated text.

#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: BEAT FX REV ROLL and REV DELAY. rekordbox has these names, but
// no manual describes them, so the sound is Mix Two's choice until it is
// compared with a rekordbox recording.
//   REV ROLL: ROLL (the sound at ON is recorded for the BEAT fraction,
//     1/16 to 16 beats) with each repeat played backward. LEVEL/DEPTH is
//     the balance between the original sound and the roll.
//   REV DELAY: a delay whose repeats play backward. Two read heads move
//     backward through windows of the BEAT length, half a window apart,
//     each faded with a Hann window. The repeats fade by 0.3. LEVEL/DEPTH
//     is the balance; the engine adds the original sound.

#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/backends/builtin/beatfxdsp.h"
#include "effects/backends/builtin/beatfxrolleffect.h"
#include "util/class.h"

class BeatFxRevRollEffect : public EffectProcessorImpl<BeatFxRollState> {
  public:
    BeatFxRevRollEffect() = default;
    ~BeatFxRevRollEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(BeatFxRollState* pState,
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

    DISALLOW_COPY_AND_ASSIGN(BeatFxRevRollEffect);
};

class BeatFxRevDelayState : public EffectState {
  public:
    // 16 beats at 120 BPM: a head reads up to two windows back.
    static constexpr double kMaxSeconds = 16.0;

    explicit BeatFxRevDelayState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        audioParametersChanged(engineParameters);
    }
    void audioParametersChanged(const mixxx::EngineParameters& engineParameters) {
        line.resize(engineParameters, kMaxSeconds);
        clear();
    }
    void clear() {
        line.clear();
        phase = 0;
        headFrames[0] = headFrames[1] = 0;
        lastShare[0] = lastShare[1] = 0;
        prevDepth = 0;
    }

    beatfx::DelayLine line;
    // 0..1 within the window of head 0; head 1 is half a window later.
    double phase;
    // The window length of each head, taken when its window starts again
    // (its gain is 0 then), so a new BEAT value does not make it jump.
    double headFrames[2];
    double lastShare[2];
    CSAMPLE_GAIN prevDepth;
};

class BeatFxRevDelayEffect : public EffectProcessorImpl<BeatFxRevDelayState> {
  public:
    BeatFxRevDelayEffect() = default;
    ~BeatFxRevDelayEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(BeatFxRevDelayState* pState,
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

    DISALLOW_COPY_AND_ASSIGN(BeatFxRevDelayEffect);
};
// End of AI-generated text.

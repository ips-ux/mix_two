#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: BEAT FX REVERB UP and REVERB DOWN. rekordbox has these names,
// but no manual describes them, so the sound is Mix Two's choice until it is
// compared with a rekordbox recording: REVERB (the same plate, BEAT sets the
// extent, LEVEL/DEPTH the balance) whose input is half the original sound
// and half the sound an octave higher (UP) or lower (DOWN).

#include <Reverb.h>

#include <array>

#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/backends/builtin/beatfxdsp.h"
#include "util/class.h"

class BeatFxShimmerReverbState : public EffectState {
  public:
    static constexpr int kChunkFrames = 256;

    explicit BeatFxShimmerReverbState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters),
              sampleRate(engineParameters.sampleRate()),
              sendPrevious(0) {
        reverb.init(sampleRate);
        shifter.resize(engineParameters);
    }

    float sampleRate;
    float sendPrevious;
    MixxxPlateX2 reverb;
    beatfx::DopplerPitchShifter shifter;
    std::array<CSAMPLE, kChunkFrames * 2> chunk{};
};

template<bool Up>
class BeatFxShimmerReverbEffect : public EffectProcessorImpl<BeatFxShimmerReverbState> {
  public:
    BeatFxShimmerReverbEffect() = default;
    ~BeatFxShimmerReverbEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(BeatFxShimmerReverbState* pState,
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

    DISALLOW_COPY_AND_ASSIGN(BeatFxShimmerReverbEffect);
};

using BeatFxReverbUp = BeatFxShimmerReverbEffect<true>;
using BeatFxReverbDown = BeatFxShimmerReverbEffect<false>;
// End of AI-generated text.

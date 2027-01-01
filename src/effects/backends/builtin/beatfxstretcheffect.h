#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: BEAT FX STRETCH. rekordbox has this name, but no manual
// describes it, so the sound is Mix Two's choice until it is compared with
// a rekordbox recording: from ON the sound of one BEAT fraction (1/16 to
// 16 beats) is recorded and played in a loop at half speed, with the pitch
// kept. Grains of 60 ms (at most the loop length) read the recording at
// normal speed, start every half grain at a point that moves at half speed,
// and are faded with Hann windows that add up to 1. LEVEL/DEPTH is the
// balance between the original sound and the stretched sound.

#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/backends/builtin/beatfxdsp.h"
#include "util/class.h"
#include "util/samplebuffer.h"

class BeatFxStretchState : public EffectState {
  public:
    static constexpr double kMaxSeconds = 8.0;
    static constexpr double kGrainSeconds = 0.060;

    explicit BeatFxStretchState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        audioParametersChanged(engineParameters);
    }
    void audioParametersChanged(const mixxx::EngineParameters& engineParameters) {
        maxFrames = static_cast<int>(kMaxSeconds * engineParameters.sampleRate());
        capacity = maxFrames + static_cast<int>(kGrainSeconds * engineParameters.sampleRate()) + 2;
        buffer = mixxx::SampleBuffer(capacity * 2);
        clear();
    }
    /// Does not write the buffer: only frames below `recorded` are read.
    void clear() {
        recorded = 0;
        loopFrames = 0;
        readPosition = 0;
        sinceGrain = 0;
        started = false;
        prevDepth = 0;
        for (auto& grain : grains) {
            grain = Grain();
        }
    }

    struct Grain {
        // The buffer index of age 0 (may be below 0: see processChannel).
        int start = 0;
        int age = 0;
        int length = 0;
    };

    mixxx::SampleBuffer buffer;
    int maxFrames = 0;
    int capacity = 0;
    int recorded = 0;
    int loopFrames = 0;
    // Where the next grain starts, in the recording; moves 0.5 per frame.
    double readPosition = 0;
    int sinceGrain = 0;
    bool started = false;
    Grain grains[2];
    CSAMPLE_GAIN prevDepth = 0;
};

class BeatFxStretchEffect : public EffectProcessorImpl<BeatFxStretchState> {
  public:
    BeatFxStretchEffect() = default;
    ~BeatFxStretchEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(BeatFxStretchState* pState,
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

    DISALLOW_COPY_AND_ASSIGN(BeatFxStretchEffect);
};
// End of AI-generated text.

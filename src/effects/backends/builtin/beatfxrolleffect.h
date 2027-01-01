#pragma once

// Mix Two: BEAT FX ROLL and SLIP ROLL (DDJ-800 manual p.72-73): when the
// effect turns on, the input is recorded for the BEAT fraction and then
// repeated. ROLL keeps that recording when the beat fraction changes and
// repeats a different length of it; SLIP ROLL records again. LEVEL/DEPTH
// is the balance between the original sound and the roll.

#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/backends/builtin/beatfxdsp.h"
#include "util/class.h"

class BeatFxRollState : public EffectState {
  public:
    static constexpr double kMaxSeconds = 8.0;

    explicit BeatFxRollState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        audioParametersChanged(engineParameters);
    }
    void audioParametersChanged(const mixxx::EngineParameters& engineParameters) {
        maxFrames = static_cast<int>(kMaxSeconds * engineParameters.sampleRate());
        buffer = mixxx::SampleBuffer(maxFrames * 2);
        clear();
    }
    void clear() {
        // AI-generated (Claude Code). Start of AI-generated text.
        // The buffer is not written here (up to 6 MB at 96 kHz, too much for
        // the audio thread): the roll reads only frames below `recorded`,
        // which starts again at 0.
        // End of AI-generated text.
        recorded = 0;
        position = 0;
        loopFrames = 0;
        prevDepth = 0;
        // AI-generated (Claude Code). Start of AI-generated text.
        declicker.clear();
        lastRollLeft = lastRollRight = 0;
        jumped = false;
        beatIndex = -1;
        pendingLoopFrames = 0;
        looping = false;
        fadeFrom = 0;
        fadeCount = 1 << 30;
        lastIndex = -1;
        passFrames = 0;
        // End of AI-generated text.
    }

    mixxx::SampleBuffer buffer;
    int maxFrames;
    int recorded;   // frames recorded so far
    int position;   // playback position in the loop
    int loopFrames; // the loop length in use
    CSAMPLE_GAIN prevDepth;
    // AI-generated (Claude Code). Start of AI-generated text.
    // A new recording or a loop that starts again early makes the roll sound
    // jump: the declicker removes the step.
    beatfx::Declicker declicker;
    CSAMPLE lastRollLeft;
    CSAMPLE lastRollRight;
    bool jumped;
    // The BEAT step in use. Only a new step records again (SLIP ROLL); a
    // tempo change only scales the loop.
    int beatIndex;
    // A new loop length after a tempo change, taken when the loop starts
    // again (position 0), so the seam crossfade does not move inside a pass.
    // 0 = none.
    int pendingLoopFrames;
    // True once the first pass (the live sound while it records) is over.
    bool looping;
    // Each pass starts with a crossfade from the sound that would have
    // followed (buffer index fadeFrom on) into the start of the loop, so
    // the join is continuous. fadeCount counts its frames.
    int fadeFrom;
    int fadeCount;
    // The buffer index heard last.
    int lastIndex;
    // REV ROLL: the length of the pass that plays now (at most `recorded`).
    int passFrames;
    // End of AI-generated text.
};

template<bool Slip>
class BeatFxRollEffect : public EffectProcessorImpl<BeatFxRollState> {
  public:
    BeatFxRollEffect() = default;
    ~BeatFxRollEffect() override = default;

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

    DISALLOW_COPY_AND_ASSIGN(BeatFxRollEffect);
};

using BeatFxRoll = BeatFxRollEffect<false>;
using BeatFxSlipRoll = BeatFxRollEffect<true>;

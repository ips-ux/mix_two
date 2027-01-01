#pragma once

// Mix Two: BEAT FX PITCH (DDJ-800 manual p.72): the BEAT buttons set the
// pitch of the effect sound between -50 and +100 %, and LEVEL/DEPTH scales
// it: all the way counterclockwise is the original pitch. Shifting is done
// by Rubber Band, as Mixxx's Pitch Shift.

#include <atomic>
#include <memory>

#include "effects/backends/builtin/beatfxcommon.h"
#include "util/class.h"

namespace RubberBand {
class RubberBandStretcher;
}

class BeatFxPitchState : public EffectState {
  public:
    explicit BeatFxPitchState(const mixxx::EngineParameters& engineParameters);
    ~BeatFxPitchState() override;
    void audioParametersChanged(const mixxx::EngineParameters& engineParameters);

    // AI-generated (Claude Code). Start of AI-generated text.
    // Two stretchers: the audio thread plays `active`. At OFF it swaps to the
    // other one if that one is clean, and hands the used one over by setting
    // its `used` flag. A timer on the main thread (not the audio thread)
    // calls reset() on every used stretcher and clears the flag; until then
    // the audio thread does not touch it. If the spare is not clean yet (a
    // very fast OFF and ON), the audio thread keeps the used one and drains
    // its old sound at the next ON (`stale`, `discardFrames`).
    std::unique_ptr<RubberBand::RubberBandStretcher> pStretchers[2];
    std::atomic<bool> used[2];
    int active = 0;
    RubberBand::RubberBandStretcher* stretcher() const {
        return pStretchers[active].get();
    }
    // End of AI-generated text.
    mixxx::SampleBuffer planar[2];
    // AI-generated (Claude Code). Start of AI-generated text.
    // The share of the shifted sound in the output, 0..1.
    double wetShare = 0;
    // The fallback when the spare is not clean: at OFF the stretcher keeps
    // the old sound (`stale`); at the next ON its output is thrown away
    // until the old sound is out (`discardFrames`), and the original sound
    // plays.
    bool stale = false;
    SINT discardFrames = 0;

    /// Not on the audio thread: resets the used stretchers of this state.
    /// Returns how many it reset.
    int resetUsedStretchers();
    /// Not on the audio thread: resets the used stretchers of every PITCH
    /// state (the main-thread timer calls it every 50 ms; tests call it).
    /// Returns how many it reset.
    static int resetUsedStretchersNow();
    // End of AI-generated text.
};

class BeatFxPitchEffect : public EffectProcessorImpl<BeatFxPitchState> {
  public:
    BeatFxPitchEffect() = default;
    ~BeatFxPitchEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(BeatFxPitchState* pState,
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

    DISALLOW_COPY_AND_ASSIGN(BeatFxPitchEffect);
};

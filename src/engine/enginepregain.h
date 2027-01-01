#pragma once

#include "control/pollingcontrolproxy.h"
#include "engine/engineobject.h"
#include "util/performancetimer.h"

class ControlAudioTaperPot;
class ControlPotmeter;
class ControlObject;

// The pregain control alters the volume of the track based on several inputs,
// including user pregain adjustment, ReplayGain value, and vinyl-like
// adjustments in volume relative to playback speed.
class EnginePregain : public EngineObject {
    Q_OBJECT
  public:
    EnginePregain(const QString& group);
    ~EnginePregain() override;

    // If the user is scratching and the record reverses direction, the volume
    // will be ramped to zero and back up again to mimic a vinyl scratch.
    // If the user is not scratching and the direction is reversed
    // (e.g. reverse button is pressed), the audio will be immediately
    // reversed without a ramp to zero.
    void setSpeedAndScratching(double speed, bool scratching);

    void process(CSAMPLE* pInOut, const std::size_t bufferSize) override;

    void collectFeatures(GroupFeatureState* pGroupFeatures) const override;

    // AI-generated (Claude Code). Start of AI-generated text.
    // Mix Two: Output Level, as in rekordbox's mixer preferences. It lowers
    // every deck by the same amount, before EQ and effects, to give headroom.
    // [App],output_level holds the level in dB: 0 (NONE) or -3 .. -21 in
    // steps of 3. Any other value counts as NONE.
    static CSAMPLE_GAIN outputLevelGain(double levelDb);
    // End of AI-generated text.

  private:
    double m_dSpeed;
    double m_dOldSpeed;
    double m_dNonScratchSpeed;
    bool m_scratching;
    CSAMPLE_GAIN m_fPrevGain;
    ControlAudioTaperPot* m_pPotmeterPregain;
    ControlObject* m_pTotalGain;
    ControlObject* m_pCOReplayGain;
    ControlObject* m_pPassthroughEnabled;
    static ControlPotmeter* s_pReplayGainBoost;
    static ControlPotmeter* s_pDefaultBoost;
    static ControlObject* s_pEnableReplayGain;
    bool m_bSmoothFade;
    PollingControlProxy m_outputLevel;
    PerformanceTimer m_timer;
};

#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the mixer EQ of a Pioneer DJM-900NXS2 and its ISOLATOR mode.
// The DJM-900NXS2 manual and the DDJ-800 specification give the range of
// each band: -26 dB to +6 dB. The knob law and the crossover points of the
// Pioneer units are not published. Mix Two uses a knob law that is linear in
// dB on each half of the knob, and the crossover points of
// Preferences > Mixer.

#include <QMap>

#include "control/pollingcontrolproxy.h"
#include "effects/backends/builtin/linkwitzriley8eqeffect.h"
#include "effects/backends/builtin/lvmixeqbase.h"
#include "effects/backends/effectprocessor.h"
#include "engine/filters/enginefilterbessel4.h"
#include "util/class.h"
#include "util/types.h"

class DjmEqGroupState : public LVMixEQEffectGroupState<EngineFilterBessel4Low> {
  public:
    explicit DjmEqGroupState(const mixxx::EngineParameters& engineParameters)
            : LVMixEQEffectGroupState<EngineFilterBessel4Low>(engineParameters) {
    }
};

// The ISOLATOR splits the sound with Linkwitz-Riley 8th-order filters
// (-48 dB/octave), so that a band at 0 is really cut.
class DjmIsolatorGroupState : public LinkwitzRiley8EQEffectGroupState {
  public:
    explicit DjmIsolatorGroupState(const mixxx::EngineParameters& engineParameters)
            : LinkwitzRiley8EQEffectGroupState(engineParameters) {
    }
};

/// The knob value of a band (0..1, 0.5 is 0 dB) as a linear gain.
/// EQ: 0 is -26 dB, 1 is +6 dB. ISOLATOR: 0 is a full cut, a value just above
/// 0 is -40 dB, 1 is +6 dB.
double djmEqKnobToGain(double knob, bool isolator);

template<class State, bool kIsolator>
class DjmMixerEqBase : public EffectProcessorImpl<State> {
  public:
    DjmMixerEqBase();
    ~DjmMixerEqBase() override = default;

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(
            State* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatureState) override;

  private:
    double bandGain(const EngineEffectParameterPointer& pPot,
            const EngineEffectParameterPointer& pKill) const;

    EngineEffectParameterPointer m_pPotLow;
    EngineEffectParameterPointer m_pPotMid;
    EngineEffectParameterPointer m_pPotHigh;

    EngineEffectParameterPointer m_pKillLow;
    EngineEffectParameterPointer m_pKillMid;
    EngineEffectParameterPointer m_pKillHigh;

    PollingControlProxy m_pLoFreqCorner;
    PollingControlProxy m_pHiFreqCorner;
};

class DjmEqEffect : public DjmMixerEqBase<DjmEqGroupState, false> {
  public:
    DjmEqEffect() = default;
    static QString getId();
    static EffectManifestPointer getManifest();

  private:
    DISALLOW_COPY_AND_ASSIGN(DjmEqEffect);
};

class DjmIsolatorEffect : public EffectProcessorImpl<DjmIsolatorGroupState> {
  public:
    DjmIsolatorEffect();
    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(
            DjmIsolatorGroupState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatureState) override;

  private:
    double bandGain(const EngineEffectParameterPointer& pPot,
            const EngineEffectParameterPointer& pKill) const;

    EngineEffectParameterPointer m_pPotLow;
    EngineEffectParameterPointer m_pPotMid;
    EngineEffectParameterPointer m_pPotHigh;
    EngineEffectParameterPointer m_pKillLow;
    EngineEffectParameterPointer m_pKillMid;
    EngineEffectParameterPointer m_pKillHigh;

    PollingControlProxy m_pLoFreqCorner;
    PollingControlProxy m_pHiFreqCorner;

    DISALLOW_COPY_AND_ASSIGN(DjmIsolatorEffect);
};
// End of AI-generated text.

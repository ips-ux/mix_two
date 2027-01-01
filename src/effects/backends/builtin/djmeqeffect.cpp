// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/backends/builtin/djmeqeffect.h"

#include "effects/backends/builtin/equalizer_util.h"
#include "effects/backends/effectmanifest.h"
#include "effects/defs.h"
#include "engine/effects/engineeffectparameter.h"
#include "util/math.h"

namespace {

// The manuals give the range of each band.
constexpr double kDjmCutDb = -26.0;
constexpr double kDjmBoostDb = 6.0;
// ISOLATOR: the last step before the full cut. Mix Two's choice.
constexpr double kIsolatorFloorDb = -40.0;

} // namespace

double djmEqKnobToGain(double knob, bool isolator) {
    knob = math_clamp(knob, 0.0, 1.0);
    if (knob >= 0.5) {
        return db2ratio(kDjmBoostDb * (knob - 0.5) * 2.0);
    }
    if (isolator) {
        if (knob <= 0.0) {
            return 0.0;
        }
        return db2ratio(kIsolatorFloorDb * (1.0 - knob * 2.0));
    }
    return db2ratio(kDjmCutDb * (1.0 - knob * 2.0));
}

template<class State, bool kIsolator>
DjmMixerEqBase<State, kIsolator>::DjmMixerEqBase()
        : m_pLoFreqCorner(kMixerProfile, kLowEqFrequency),
          m_pHiFreqCorner(kMixerProfile, kHighEqFrequency) {
}

template<class State, bool kIsolator>
void DjmMixerEqBase<State, kIsolator>::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pPotLow = parameters.value(QStringLiteral("low"));
    m_pPotMid = parameters.value(QStringLiteral("mid"));
    m_pPotHigh = parameters.value(QStringLiteral("high"));
    m_pKillLow = parameters.value(QStringLiteral("killLow"));
    m_pKillMid = parameters.value(QStringLiteral("killMid"));
    m_pKillHigh = parameters.value(QStringLiteral("killHigh"));
}

template<class State, bool kIsolator>
double DjmMixerEqBase<State, kIsolator>::bandGain(
        const EngineEffectParameterPointer& pPot,
        const EngineEffectParameterPointer& pKill) const {
    if (pKill->toBool()) {
        return 0.0;
    }
    return djmEqKnobToGain(pPot->value(), kIsolator);
}

template<class State, bool kIsolator>
void DjmMixerEqBase<State, kIsolator>::processChannel(
        State* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(groupFeatures);
    if (enableState == EffectEnableState::Disabling) {
        pState->processChannelAndPause(pInput, pOutput, engineParameters.samplesPerBuffer());
        return;
    }
    pState->processChannel(pInput,
            pOutput,
            engineParameters.samplesPerBuffer(),
            engineParameters.sampleRate(),
            bandGain(m_pPotLow, m_pKillLow),
            bandGain(m_pPotMid, m_pKillMid),
            bandGain(m_pPotHigh, m_pKillHigh),
            m_pLoFreqCorner.get(),
            m_pHiFreqCorner.get());
}

template class DjmMixerEqBase<DjmEqGroupState, false>;
template class DjmMixerEqBase<DjmIsolatorGroupState, true>;

// static
QString DjmEqEffect::getId() {
    return QStringLiteral("org.mixtwo.eq.djm900nxs2");
}

// static
EffectManifestPointer DjmEqEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    pManifest->setId(getId());
    pManifest->setName(QObject::tr("DJM-900NXS2 EQ"));
    pManifest->setShortName(QObject::tr("DJM EQ"));
    pManifest->setAuthor("Mix Two");
    pManifest->setVersion("1.0");
    pManifest->setDescription(QObject::tr(
            "The EQ of the DJM-900NXS2 mixer. Each band goes from -26 dB to +6 dB."));
    pManifest->setIsMixingEQ(true);
    pManifest->setEffectRampsFromDry(true);
    EqualizerUtil::createDjmParameters(pManifest.data());
    return pManifest;
}

// static
QString DjmIsolatorEffect::getId() {
    return QStringLiteral("org.mixtwo.eq.isolator");
}

// static
EffectManifestPointer DjmIsolatorEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    pManifest->setId(getId());
    pManifest->setName(QObject::tr("DJM-900NXS2 Isolator"));
    pManifest->setShortName(QObject::tr("DJM ISO"));
    pManifest->setAuthor("Mix Two");
    pManifest->setVersion("1.0");
    pManifest->setDescription(QObject::tr(
            "The ISOLATOR of the DJM-900NXS2 mixer. Each band goes from a full cut to +6 dB."));
    pManifest->setIsMixingEQ(true);
    pManifest->setEffectRampsFromDry(true);
    EqualizerUtil::createDjmParameters(pManifest.data());
    return pManifest;
}
// End of AI-generated text.

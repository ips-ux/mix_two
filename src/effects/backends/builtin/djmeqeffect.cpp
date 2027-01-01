// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/backends/builtin/djmeqeffect.h"

#include "effects/backends/builtin/equalizer_util.h"
#include "effects/backends/effectmanifest.h"
#include "effects/defs.h"
#include "engine/effects/engineeffectparameter.h"
#include "engine/filters/enginefilterlinkwitzriley8.h"
#include "util/math.h"
#include "util/sample.h"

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

DjmIsolatorEffect::DjmIsolatorEffect()
        : m_pLoFreqCorner(kMixerProfile, kLowEqFrequency),
          m_pHiFreqCorner(kMixerProfile, kHighEqFrequency) {
}

void DjmIsolatorEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pPotLow = parameters.value(QStringLiteral("low"));
    m_pPotMid = parameters.value(QStringLiteral("mid"));
    m_pPotHigh = parameters.value(QStringLiteral("high"));
    m_pKillLow = parameters.value(QStringLiteral("killLow"));
    m_pKillMid = parameters.value(QStringLiteral("killMid"));
    m_pKillHigh = parameters.value(QStringLiteral("killHigh"));
}

double DjmIsolatorEffect::bandGain(const EngineEffectParameterPointer& pPot,
        const EngineEffectParameterPointer& pKill) const {
    if (pKill->toBool()) {
        return 0.0;
    }
    return djmEqKnobToGain(pPot->value(), true);
}

// The band split of the Linkwitz-Riley 8 isolator of Mixxx:
// high = HP(lo) of HP(hi), mid = HP(lo) of LP(hi), low = LP(lo) of LP(hi).
// At unity the sum is an all-pass (flat level). The gains ramp over one
// buffer, so a band that goes to 0 and back does not click.
void DjmIsolatorEffect::processChannel(
        DjmIsolatorGroupState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(groupFeatures);
    const SINT numSamples = engineParameters.samplesPerBuffer();
    const auto fLow = static_cast<CSAMPLE_GAIN>(bandGain(m_pPotLow, m_pKillLow));
    const auto fMid = static_cast<CSAMPLE_GAIN>(bandGain(m_pPotMid, m_pKillMid));
    const auto fHigh = static_cast<CSAMPLE_GAIN>(bandGain(m_pPotHigh, m_pKillHigh));

    const int loFreq = static_cast<int>(m_pLoFreqCorner.get());
    const int hiFreq = static_cast<int>(m_pHiFreqCorner.get());
    if (pState->m_oldSampleRate != engineParameters.sampleRate() ||
            pState->m_loFreq != loFreq || pState->m_hiFreq != hiFreq) {
        pState->m_loFreq = loFreq;
        pState->m_hiFreq = hiFreq;
        pState->m_oldSampleRate = engineParameters.sampleRate();
        pState->setFilters(engineParameters.sampleRate(), loFreq, hiFreq);
    }

    pState->m_high2->process(pInput, pState->m_pHighBuf, numSamples);
    pState->m_low2->process(pInput, pState->m_pLowBuf, numSamples);

    SampleUtil::applyRampingGain(pState->m_pHighBuf,
            static_cast<CSAMPLE_GAIN>(pState->old_high),
            fHigh,
            numSamples);
    SampleUtil::addWithRampingGain(pState->m_pHighBuf,
            pState->m_pLowBuf,
            static_cast<CSAMPLE_GAIN>(pState->old_mid),
            fMid,
            numSamples);

    pState->m_high1->process(pState->m_pHighBuf, pState->m_pMidBuf, numSamples);
    pState->m_low1->process(pState->m_pLowBuf, pState->m_pLowBuf, numSamples);

    SampleUtil::copy2WithRampingGain(pOutput,
            pState->m_pLowBuf,
            static_cast<CSAMPLE_GAIN>(pState->old_low),
            fLow,
            pState->m_pMidBuf,
            1,
            1,
            numSamples);

    if (enableState == EffectEnableState::Disabling) {
        // The isolator is not fully dry at unity: EngineEffect fades to dry.
        pState->m_low1->pauseFilter();
        pState->m_low2->pauseFilter();
        pState->m_high1->pauseFilter();
        pState->m_high2->pauseFilter();
        pState->old_low = 1.0;
        pState->old_mid = 1.0;
        pState->old_high = 1.0;
    } else {
        pState->old_low = fLow;
        pState->old_mid = fMid;
        pState->old_high = fHigh;
    }
}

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
    EqualizerUtil::createDjmParameters(pManifest.data());
    return pManifest;
}
// End of AI-generated text.

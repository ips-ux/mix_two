// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/backends/builtin/beatfxfilterechoeffect.h"

#include "engine/effects/engineeffectparameter.h"
#include "util/rampingvalue.h"
#include "util/sample.h"

namespace {
// The repeats fade by this much each time, as ECHO.
constexpr CSAMPLE_GAIN kFeedback = 0.62f;
// SPIRAL UP / DOWN use the feedback range of SPIRAL.
constexpr CSAMPLE_GAIN kSpiralMinFeedback = 0.35f;
constexpr CSAMPLE_GAIN kSpiralMaxFeedback = 0.92f;

constexpr bool isSpiral(beatfx::EchoInsertKind kind) {
    return kind == beatfx::EchoInsertKind::SpiralUp ||
            kind == beatfx::EchoInsertKind::SpiralDown;
}
} // namespace

template<beatfx::EchoInsertKind Kind>
QString BeatFxFilterEchoEffect<Kind>::getId() {
    switch (Kind) {
    case beatfx::EchoInsertKind::HighPass:
        return QStringLiteral("org.mixtwo.beatfx.hpfecho");
    case beatfx::EchoInsertKind::LowPass:
        return QStringLiteral("org.mixtwo.beatfx.lpfecho");
    case beatfx::EchoInsertKind::BandPass:
        return QStringLiteral("org.mixtwo.beatfx.bpfecho");
    case beatfx::EchoInsertKind::Crush:
        return QStringLiteral("org.mixtwo.beatfx.crushecho");
    case beatfx::EchoInsertKind::PitchUp:
        return QStringLiteral("org.mixtwo.beatfx.upecho");
    case beatfx::EchoInsertKind::PitchDown:
        return QStringLiteral("org.mixtwo.beatfx.downecho");
    case beatfx::EchoInsertKind::SpiralUp:
        return QStringLiteral("org.mixtwo.beatfx.spiralup");
    case beatfx::EchoInsertKind::SpiralDown:
    default:
        return QStringLiteral("org.mixtwo.beatfx.spiraldown");
    }
}

template<beatfx::EchoInsertKind Kind>
EffectManifestPointer BeatFxFilterEchoEffect<Kind>::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    QString name;
    QString description;
    switch (Kind) {
    case beatfx::EchoInsertKind::HighPass:
        name = QStringLiteral("HPF ECHO");
        description = QObject::tr("An echo whose repeats lose more of the low range each time.");
        break;
    case beatfx::EchoInsertKind::LowPass:
        name = QStringLiteral("LPF ECHO");
        description = QObject::tr("An echo whose repeats lose more of the high range each time.");
        break;
    case beatfx::EchoInsertKind::BandPass:
        name = QStringLiteral("BPF ECHO");
        description = QObject::tr("An echo whose repeats keep only the mid range.");
        break;
    case beatfx::EchoInsertKind::Crush:
        name = QStringLiteral("CRUSH ECHO");
        description = QObject::tr("An echo whose repeats are more crushed each time.");
        break;
    case beatfx::EchoInsertKind::PitchUp:
        name = QStringLiteral("UP ECHO");
        description = QObject::tr("An echo whose pitch goes up at each repeat.");
        break;
    case beatfx::EchoInsertKind::PitchDown:
        name = QStringLiteral("DOWN ECHO");
        description = QObject::tr("An echo whose pitch goes down at each repeat.");
        break;
    case beatfx::EchoInsertKind::SpiralUp:
        name = QStringLiteral("SPIRAL UP");
        description = QObject::tr("A reverberating delay whose pitch goes up.");
        break;
    case beatfx::EchoInsertKind::SpiralDown:
        name = QStringLiteral("SPIRAL DOWN");
        description = QObject::tr("A reverberating delay whose pitch goes down.");
        break;
    }
    beatfx::setCommonManifest(pManifest, getId(), name, description);
    beatfx::addBeatParameter(pManifest);
    beatfx::addDepthParameter(pManifest,
            isSpiral(Kind)
                    ? QObject::tr("Feedback, and the balance between the original "
                                  "sound and the effect sound")
                    : QObject::tr("Balance between the original sound and the echo"));
    return pManifest;
}

template<beatfx::EchoInsertKind Kind>
void BeatFxFilterEchoEffect<Kind>::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pBeat = parameters.value("beat");
    m_pDepth = parameters.value("depth");
}

template<beatfx::EchoInsertKind Kind>
void BeatFxFilterEchoEffect<Kind>::processChannel(BeatFxFilterEchoState<Kind>* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double sampleRate = engineParameters.sampleRate();
    const int frames = engineParameters.framesPerBuffer();
    const double seconds = beatfx::beatFraction(m_pBeat->value()) * beatfx::beatSeconds(groupFeatures);
    pState->echo.beginBuffer(seconds * sampleRate, frames, sampleRate);
    const auto depth = static_cast<CSAMPLE_GAIN>(m_pDepth->value());
    const CSAMPLE_GAIN feedback = isSpiral(Kind)
            ? kSpiralMinFeedback + (kSpiralMaxFeedback - kSpiralMinFeedback) * depth
            : kFeedback;
    const RampingValue<CSAMPLE_GAIN> wet(pState->prevDepth, depth, frames);
    for (int f = 0; f < frames; ++f) {
        CSAMPLE echoL, echoR;
        pState->echo.process(pInput[f * 2], pInput[f * 2 + 1], feedback, sampleRate, &echoL, &echoR);
        // The engine adds the dry sound (the gain law of ECHO).
        const CSAMPLE_GAIN w = wet.getNth(f);
        pOutput[f * 2] = echoL * w;
        pOutput[f * 2 + 1] = echoR * w;
    }
    if (enableState == EffectEnableState::Disabling) {
        SampleUtil::applyRampingGain(pOutput, 1.0, 0.0, engineParameters.samplesPerBuffer());
        pState->clear();
    } else {
        pState->prevDepth = depth;
    }
}

template class BeatFxFilterEchoEffect<beatfx::EchoInsertKind::HighPass>;
template class BeatFxFilterEchoEffect<beatfx::EchoInsertKind::LowPass>;
template class BeatFxFilterEchoEffect<beatfx::EchoInsertKind::BandPass>;
template class BeatFxFilterEchoEffect<beatfx::EchoInsertKind::Crush>;
template class BeatFxFilterEchoEffect<beatfx::EchoInsertKind::PitchUp>;
template class BeatFxFilterEchoEffect<beatfx::EchoInsertKind::PitchDown>;
template class BeatFxFilterEchoEffect<beatfx::EchoInsertKind::SpiralUp>;
template class BeatFxFilterEchoEffect<beatfx::EchoInsertKind::SpiralDown>;
// End of AI-generated text.

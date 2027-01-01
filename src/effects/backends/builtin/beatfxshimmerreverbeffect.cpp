// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/backends/builtin/beatfxshimmerreverbeffect.h"

#include "engine/effects/engineeffectparameter.h"
#include "util/sample.h"

namespace {
// The same plate settings as REVERB.
constexpr float kMinDecay = 0.15f;
constexpr float kMaxDecay = 0.96f;
constexpr float kBandwidth = 0.75f;
constexpr float kDamping = 0.35f;
} // namespace

template<bool Up>
QString BeatFxShimmerReverbEffect<Up>::getId() {
    return Up ? QStringLiteral("org.mixtwo.beatfx.reverbup")
              : QStringLiteral("org.mixtwo.beatfx.reverbdown");
}

template<bool Up>
EffectManifestPointer BeatFxShimmerReverbEffect<Up>::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    beatfx::setCommonManifest(pManifest,
            getId(),
            Up ? QStringLiteral("REVERB UP") : QStringLiteral("REVERB DOWN"),
            Up ? QObject::tr("A reverberation with the sound an octave higher in it.")
               : QObject::tr("A reverberation with the sound an octave lower in it."));
    beatfx::addBeatParameter(pManifest);
    beatfx::addDepthParameter(pManifest,
            QObject::tr("Balance between the original sound and the effect sound"));
    return pManifest;
}

template<bool Up>
void BeatFxShimmerReverbEffect<Up>::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pBeat = parameters.value("beat");
    m_pDepth = parameters.value("depth");
}

template<bool Up>
void BeatFxShimmerReverbEffect<Up>::processChannel(BeatFxShimmerReverbState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(groupFeatures);
    const double step = m_pBeat->value() / static_cast<double>(beatfx::kBeatFractions.size() - 1);
    const float decay = kMinDecay + static_cast<float>(step) * (kMaxDecay - kMinDecay);
    const auto send = static_cast<float>(m_pDepth->value());
    const double sampleRate = engineParameters.sampleRate();
    const double ratio = Up ? 2.0 : 0.5;

    if (pState->sampleRate != engineParameters.sampleRate()) {
        pState->reverb.setSamplerate(engineParameters.sampleRate());
        pState->sampleRate = engineParameters.sampleRate();
    }
    if (enableState == EffectEnableState::Enabling) {
        pState->reverb.activate();
        pState->shifter.clear();
    }
    const int frames = engineParameters.framesPerBuffer();
    float sendPrevious = pState->sendPrevious;
    for (int start = 0; start < frames; start += BeatFxShimmerReverbState::kChunkFrames) {
        const int n = std::min(BeatFxShimmerReverbState::kChunkFrames, frames - start);
        for (int i = 0; i < n; ++i) {
            const CSAMPLE inL = pInput[(start + i) * 2];
            const CSAMPLE inR = pInput[(start + i) * 2 + 1];
            CSAMPLE l = inL;
            CSAMPLE r = inR;
            pState->shifter.process(ratio, sampleRate, &l, &r);
            pState->chunk[i * 2] = 0.5f * (inL + l);
            pState->chunk[i * 2 + 1] = 0.5f * (inR + r);
        }
        pState->reverb.processBuffer(pState->chunk.data(),
                pOutput + start * 2,
                static_cast<uint>(n * 2),
                kBandwidth,
                decay,
                kDamping,
                send,
                sendPrevious);
        sendPrevious = send;
    }

    if (enableState == EffectEnableState::Disabling) {
        SampleUtil::applyRampingGain(pOutput, 1.0, 0.0, engineParameters.samplesPerBuffer());
        pState->sendPrevious = 0;
    } else {
        pState->sendPrevious = send;
    }
}

template class BeatFxShimmerReverbEffect<true>;
template class BeatFxShimmerReverbEffect<false>;
// End of AI-generated text.

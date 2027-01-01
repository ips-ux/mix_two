// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/backends/builtin/beatfxnoiseeffect.h"

#include "effects/backends/builtin/beatfxflangereffect.h"
#include "engine/effects/engineeffectparameter.h"
#include "util/rampingvalue.h"
#include "util/sample.h"

namespace {
constexpr double kLowHz = 500.0;
constexpr double kHighHz = 10000.0;
constexpr double kQ = 1.5;
constexpr CSAMPLE_GAIN kMaxLevel = 0.25f;
} // namespace

// static
QString BeatFxNoiseEffect::getId() {
    return QStringLiteral("org.mixtwo.beatfx.noise");
}

// static
EffectManifestPointer BeatFxNoiseEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    beatfx::setCommonManifest(pManifest,
            getId(),
            QStringLiteral("NOISE"),
            QObject::tr("Noise whose sound rises at each beat fraction, mixed "
                        "into the sound."));
    beatfx::addBeatParameter(pManifest);
    beatfx::addDepthParameter(pManifest, QObject::tr("Volume of the noise"));
    return pManifest;
}

void BeatFxNoiseEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pBeat = parameters.value("beat");
    m_pDepth = parameters.value("depth");
}

void BeatFxNoiseEffect::processChannel(BeatFxNoiseState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(pInput);
    const double fraction = beatfx::beatFraction(m_pBeat->value());
    const double sampleRate = engineParameters.sampleRate();
    const double cycleFrames = fraction * beatfx::beatSeconds(groupFeatures) * sampleRate;
    const int frames = engineParameters.framesPerBuffer();
    double phase = beatFxSweepPhase(pState->phase, groupFeatures, fraction, sampleRate, frames);
    const auto level = static_cast<CSAMPLE_GAIN>(m_pDepth->value()) * kMaxLevel;
    const RampingValue<CSAMPLE_GAIN> gain(pState->prevLevel, level, frames);
    const double octaves = std::log2(kHighHz / kLowHz);
    for (int f = 0; f < frames; ++f) {
        pState->svf.set(kLowHz * std::exp2(phase * octaves), kQ, sampleRate);
        phase += 1.0 / cycleFrames;
        if (phase >= 1.0) {
            phase -= 1.0;
        }
        uint32_t& seed = pState->seed;
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        CSAMPLE l = static_cast<CSAMPLE>(seed / 4294967295.0 * 2.0 - 1.0);
        CSAMPLE r = l;
        pState->svf.process(beatfx::Svf::Mode::BandPass, &l, &r);
        // The engine adds the original sound.
        const CSAMPLE_GAIN g = gain.getNth(f);
        pOutput[f * 2] = l * g;
        pOutput[f * 2 + 1] = r * g;
    }
    pState->phase = phase;
    if (enableState == EffectEnableState::Disabling) {
        SampleUtil::applyRampingGain(pOutput, 1.0, 0.0, engineParameters.samplesPerBuffer());
        pState->clear();
    } else {
        pState->prevLevel = level;
    }
}
// End of AI-generated text.

#include "effects/backends/builtin/beatfxenigmajeteffect.h"

#include "engine/effects/engineeffectparameter.h"
#include "util/rampingvalue.h"
#include "util/sample.h"

namespace {
// A rising pitch is a shortening delay, so the sweep runs from the long
// end to the short end on a log scale.
constexpr double kMinMs = 0.3;
constexpr double kMaxMs = 12.0;
constexpr CSAMPLE_GAIN kFeedback = 0.45f;
// AI-generated (Claude Code). Start of AI-generated text.
// Make-up gain of the effect sound (choice): without it, full LEVEL/DEPTH
// was 3.3 dB quieter than the original sound on pink-like noise, so the
// sound dropped when the effect came on. Set from that measurement of this
// code, not from rekordbox.
constexpr CSAMPLE_GAIN kMakeup = 1.467f;
// End of AI-generated text.
} // namespace

// static
QString BeatFxEnigmaJetEffect::getId() {
    return QStringLiteral("org.mixtwo.beatfx.enigmajet");
}

// static
EffectManifestPointer BeatFxEnigmaJetEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    beatfx::setCommonManifest(pManifest,
            getId(),
            QStringLiteral("ENIGMA JET"),
            QObject::tr("A flanger whose pitch seems to rise or fall without "
                        "end, one sweep per beat fraction."));
    pManifest->setAddDryToWet(false);
    beatfx::addSignedBeatParameter(pManifest);
    beatfx::addDepthParameter(pManifest,
            QObject::tr("Counterclockwise: the original sound only. "
                        "Clockwise: more effect."));
    return pManifest;
}

void BeatFxEnigmaJetEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pBeat = parameters.value("beat");
    m_pDepth = parameters.value("depth");
}

void BeatFxEnigmaJetEffect::processChannel(BeatFxEnigmaJetState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double sampleRate = engineParameters.sampleRate();
    // AI-generated (Claude Code). Start of AI-generated text.
    // The magnitude of the beat value is the sweep length; a negative value
    // makes the pitch fall. The delay line is 50 ms long whatever the sweep
    // length, so a 64-beat sweep at 60 BPM (about 3 million frames) only
    // makes the step per frame very small.
    // End of AI-generated text.
    const double beats = beatfx::signedBeats(m_pBeat->value());
    const double cycleFrames = std::abs(beats) * beatfx::beatSeconds(groupFeatures) * sampleRate;
    const double step = (beats < 0 ? -1.0 : 1.0) / cycleFrames;
    const auto depth = static_cast<CSAMPLE_GAIN>(m_pDepth->value());
    const RampingValue<CSAMPLE_GAIN> mix(pState->prevDepth, depth, engineParameters.framesPerBuffer());
    const double logRange = std::log(kMaxMs / kMinMs);

    const int frames = engineParameters.framesPerBuffer();
    for (int f = 0; f < frames; ++f) {
        const CSAMPLE inL = pInput[f * 2];
        const CSAMPLE inR = pInput[f * 2 + 1];
        CSAMPLE wetL = 0, wetR = 0;
        for (int v = 0; v < 2; ++v) {
            double pos = pState->sweep + 0.5 * v;
            pos -= std::floor(pos);
            // pos 0 = longest delay, 1 = shortest: the pitch rises through it.
            const double ms = kMaxMs * std::exp(-logRange * pos);
            CSAMPLE dL, dR;
            pState->line.read(ms * 0.001 * sampleRate, &dL, &dR);
            const CSAMPLE window = static_cast<CSAMPLE>(0.5 - 0.5 * std::cos(2.0 * M_PI * pos));
            wetL += dL * window;
            wetR += dR * window;
        }
        pState->line.write(beatfx::softLimit(inL + wetL * kFeedback),
                beatfx::softLimit(inR + wetR * kFeedback));
        pState->sweep += step;
        pState->sweep -= std::floor(pState->sweep);
        const CSAMPLE_GAIN m = mix.getNth(f);
        // AI-generated (Claude Code). Start of AI-generated text.
        // The make-up gain keeps full LEVEL/DEPTH as loud as the original
        // sound (pink-like noise).
        // End of AI-generated text.
        pOutput[f * 2] = inL * (1 - m) + kMakeup * 0.5f * (inL + wetL) * m;
        pOutput[f * 2 + 1] = inR * (1 - m) + kMakeup * 0.5f * (inR + wetR) * m;
    }

    // AI-generated (Claude Code). Start of AI-generated text.
    // Fade to the original sound at off, so it does not click.
    // End of AI-generated text.
    beatfx::fadeWetToDry(pInput, pOutput, frames, enableState);
    if (enableState == EffectEnableState::Disabling) {
        pState->clear();
    } else {
        pState->prevDepth = depth;
    }
}

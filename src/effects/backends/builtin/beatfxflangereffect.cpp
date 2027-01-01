#include "effects/backends/builtin/beatfxflangereffect.h"

#include "engine/effects/engineeffectparameter.h"
#include "util/rampingvalue.h"
#include "util/sample.h"

namespace {
constexpr double kFlangerMinMs = 0.4;
constexpr double kFlangerMaxMs = 7.0;
constexpr CSAMPLE_GAIN kFlangerFeedback = 0.55f;
constexpr double kPhaserMinHz = 180.0;
constexpr double kPhaserMaxHz = 3200.0;
constexpr CSAMPLE_GAIN kPhaserFeedback = 0.4f;
// AI-generated (Claude Code). Start of AI-generated text.
// Fastest movement after a new BEAT value (choice): the FLANGER delay by
// 0.75 ms per ms, the PHASER corner by 500 octaves per second. The fastest
// sweep (1/16 beat at 180 BPM) moves 0.63 ms per ms and 400 octaves per
// second, so the sweep itself is not limited up to about 210 BPM.
constexpr double kFlangerMaxMsPerSecond = 750.0;
constexpr double kPhaserMaxOctavesPerSecond = 500.0;
// Make-up gains of the effect sound (choice): without them, full LEVEL/DEPTH
// was 2.4 dB (FLANGER) and 2.3 dB (PHASER) quieter than the original sound
// on pink-like noise. Set from that measurement of this code, not from
// rekordbox.
constexpr CSAMPLE_GAIN kFlangerMakeup = 1.314f;
constexpr CSAMPLE_GAIN kPhaserMakeup = 1.298f;
// End of AI-generated text.
} // namespace

template<bool Phaser>
QString BeatFxSweepEffect<Phaser>::getId() {
    return Phaser ? QStringLiteral("org.mixtwo.beatfx.phaser")
                  : QStringLiteral("org.mixtwo.beatfx.flanger");
}

template<bool Phaser>
EffectManifestPointer BeatFxSweepEffect<Phaser>::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    beatfx::setCommonManifest(pManifest,
            getId(),
            Phaser ? QStringLiteral("PHASER") : QStringLiteral("FLANGER"),
            Phaser ? QObject::tr("A phaser sweeps once per beat fraction.")
                   : QObject::tr("A flanger sweeps once per beat fraction."));
    pManifest->setAddDryToWet(false);
    beatfx::addWideBeatParameter(pManifest);
    beatfx::addDepthParameter(pManifest,
            QObject::tr("Counterclockwise: the original sound only. "
                        "Clockwise: more effect."));
    return pManifest;
}

template<bool Phaser>
void BeatFxSweepEffect<Phaser>::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pBeat = parameters.value("beat");
    m_pDepth = parameters.value("depth");
}

template<bool Phaser>
void BeatFxSweepEffect<Phaser>::processChannel(BeatFxSweepState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double fraction = beatfx::wideBeatFraction(m_pBeat->value());
    const double sampleRate = engineParameters.sampleRate();
    const double cycleFrames = fraction * beatfx::beatSeconds(groupFeatures) * sampleRate;
    const int frames = engineParameters.framesPerBuffer();
    double phase = beatFxSweepPhase(pState->phase, groupFeatures, fraction, sampleRate, frames);

    const auto depth = static_cast<CSAMPLE_GAIN>(m_pDepth->value());
    const RampingValue<CSAMPLE_GAIN> mix(pState->prevDepth, depth, frames);

    for (int f = 0; f < frames; ++f) {
        // One triangle cycle per beat fraction, 0..1..0.
        const double tri = 1.0 - std::abs(2.0 * phase - 1.0);
        phase += 1.0 / cycleFrames;
        if (phase >= 1.0) {
            phase -= 1.0;
        }
        const CSAMPLE inL = pInput[f * 2];
        const CSAMPLE inR = pInput[f * 2 + 1];
        CSAMPLE wetL, wetR;
        if (Phaser) {
            // Six first-order all-pass stages, corner swept on a log scale.
            // AI-generated (Claude Code). Start of AI-generated text.
            // The corner moves at a limited speed (in octaves).
            // End of AI-generated text.
            const double octaves = pState->cornerSlew.next(
                    tri * std::log2(kPhaserMaxHz / kPhaserMinHz),
                    kPhaserMaxOctavesPerSecond / sampleRate);
            const double hz = kPhaserMinHz * std::exp2(octaves);
            const double t = std::tan(M_PI * hz / sampleRate);
            const CSAMPLE a = static_cast<CSAMPLE>((t - 1.0) / (t + 1.0));
            CSAMPLE xL = inL + pState->feedbackL * kPhaserFeedback;
            CSAMPLE xR = inR + pState->feedbackR * kPhaserFeedback;
            for (int s = 0; s < BeatFxSweepState::kPhaserStages; ++s) {
                const CSAMPLE yL = a * xL + pState->apL[s];
                pState->apL[s] = xL - a * yL;
                xL = yL;
                const CSAMPLE yR = a * xR + pState->apR[s];
                pState->apR[s] = xR - a * yR;
                xR = yR;
            }
            pState->feedbackL = xL;
            pState->feedbackR = xR;
            wetL = kPhaserMakeup * 0.5f * (inL + xL);
            wetR = kPhaserMakeup * 0.5f * (inR + xR);
        } else {
            // AI-generated (Claude Code). Start of AI-generated text.
            // The delay moves at a limited speed.
            // End of AI-generated text.
            const double ms = pState->delaySlew.next(
                    kFlangerMinMs + (kFlangerMaxMs - kFlangerMinMs) * tri,
                    kFlangerMaxMsPerSecond / sampleRate);
            CSAMPLE dL, dR;
            pState->line.read(ms * 0.001 * sampleRate, &dL, &dR);
            pState->line.write(beatfx::softLimit(inL + dL * kFlangerFeedback),
                    beatfx::softLimit(inR + dR * kFlangerFeedback));
            wetL = kFlangerMakeup * 0.5f * (inL + dL);
            wetR = kFlangerMakeup * 0.5f * (inR + dR);
        }
        const CSAMPLE_GAIN m = mix.getNth(f);
        pOutput[f * 2] = inL * (1 - m) + wetL * m;
        pOutput[f * 2 + 1] = inR * (1 - m) + wetR * m;
    }
    pState->phase = phase;

    // AI-generated (Claude Code). Start of AI-generated text.
    // Fade to the original sound at off, so it does not click.
    beatfx::fadeWetToDry(pInput, pOutput, frames, enableState);
    // End of AI-generated text.
    if (enableState == EffectEnableState::Disabling) {
        pState->clear();
    } else {
        pState->prevDepth = depth;
    }
}

template class BeatFxSweepEffect<false>;
template class BeatFxSweepEffect<true>;

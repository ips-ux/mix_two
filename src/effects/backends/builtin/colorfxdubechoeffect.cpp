#include "effects/backends/builtin/colorfxdubechoeffect.h"

#include "engine/effects/engineeffectparameter.h"
#include "util/rampingvalue.h"
#include "util/sample.h"

namespace {
// The echo repeats every 3/8 beat (a dub "slap" that lands off the beat).
constexpr double kDelayBeats = 0.375;
constexpr CSAMPLE_GAIN kFeedback = 0.6f;
// Left: band-pass on the mids. Right: high-pass on the highs.
constexpr double kMidHz = 900.0;
constexpr double kMidQ = 0.8;
constexpr double kHighHz = 2800.0;
// AI-generated (Claude Code). Start of AI-generated text.
// Choice: the echo time glides with a time constant of 50 ms after a tempo
// change; an echo below this level (-100 dBFS) counts as silent.
constexpr double kDelayGlideSeconds = 0.050;
constexpr CSAMPLE kSilentTail = 1e-5f;
// End of AI-generated text.
} // namespace

// static
QString ColorFxDubEchoEffect::getId() {
    return QStringLiteral("org.mixtwo.colorfx.dubecho");
}

// static
EffectManifestPointer ColorFxDubEchoEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    colorfx::setCommonManifest(pManifest,
            getId(),
            QStringLiteral("DUB ECHO"),
            QObject::tr("An echo repeats and fades after the sound."),
            QObject::tr("Left: echo on the mid range only. Right: echo on "
                        "the high range only. Farther from the centre is more echo."));
    return pManifest;
}

void ColorFxDubEchoEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pColor = parameters.value("color");
}

void ColorFxDubEchoEffect::processChannel(ColorFxDubEchoState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    // AI-generated (Claude Code). Start of AI-generated text.
    // The knob is smoothed per block of colorfx::kBlockFrames frames; the
    // echo time glides (time constant kDelayGlideSeconds) after a tempo
    // change instead of jumping. The dry sound is not clamped. With the
    // knob at rest in the centre and the echo tail below -100 dBFS, the
    // output is the input, sample for sample.
    const double target = m_pColor->value();
    const double sampleRate = engineParameters.sampleRate();
    const int frames = engineParameters.framesPerBuffer();
    double targetDelay = kDelayBeats * beatfx::beatSeconds(groupFeatures) * sampleRate;
    targetDelay = std::min(targetDelay, pState->line.frames() - 2.0);
    const bool targetAtCentre = std::abs(target - 0.5) * 2.0 <= colorfx::kDeadZone;

    if (targetAtCentre && pState->knob.atCentre() && pState->tailSilent &&
            pState->prevSend == 0 && pState->prevSendHigh == 0) {
        SampleUtil::copy(pOutput, pInput, engineParameters.samplesPerBuffer());
        if (pState->delayFrames >= 0) {
            // Once, when the bypass starts: no old echo comes back later.
            pState->line.clear();
            pState->band.clear();
            pState->high.clear();
            pState->delayFrames = -1;
        }
    } else {
        if (pState->delayFrames < 0) {
            pState->delayFrames = targetDelay;
        }
        CSAMPLE peak = 0;
        for (int start = 0; start < frames; start += colorfx::kBlockFrames) {
            const int n = std::min(colorfx::kBlockFrames, frames - start);
            const colorfx::Turn t = colorfx::turn(pState->knob.step(target, n, sampleRate));
            const double d0 = pState->delayFrames;
            const double glide = 1.0 - std::exp(-n / (kDelayGlideSeconds * sampleRate));
            const double d1 = d0 + (targetDelay - d0) * glide;
            pState->delayFrames = d1;

            pState->band.set(colorfx::Biquad::Type::BandPass, kMidHz, kMidQ, sampleRate);
            pState->high.set(colorfx::Biquad::Type::HighPass, kHighHz, 0.8, sampleRate);
            const double amount = t.amount <= colorfx::kDeadZone ? 0.0 : t.amount;
            const auto midTarget = static_cast<CSAMPLE_GAIN>(t.right ? 0.0 : amount);
            const auto highTarget = static_cast<CSAMPLE_GAIN>(t.right ? amount : 0.0);
            const RampingValue<CSAMPLE_GAIN> mid(pState->prevSend, midTarget, n);
            const RampingValue<CSAMPLE_GAIN> high(pState->prevSendHigh, highTarget, n);

            const CSAMPLE* pIn = pInput + start * 2;
            CSAMPLE* pOut = pOutput + start * 2;
            for (int f = 0; f < n; ++f) {
                CSAMPLE eL, eR;
                pState->line.read(d0 + (d1 - d0) * (f + 1) / n, &eL, &eR);
                const CSAMPLE_GAIN sMid = mid.getNth(f);
                const CSAMPLE_GAIN sHigh = high.getNth(f);
                // Only the chosen band enters the echo, scaled by the knob.
                // The repeats go back into the line without the band filter.
                CSAMPLE midL = pIn[f * 2] * sMid;
                CSAMPLE midR = pIn[f * 2 + 1] * sMid;
                pState->band.run(&midL, &midR);
                CSAMPLE highL = pIn[f * 2] * sHigh;
                CSAMPLE highR = pIn[f * 2 + 1] * sHigh;
                pState->high.run(&highL, &highR);
                pState->line.write(colorfx::clampSample(midL + highL + eL * kFeedback),
                        colorfx::clampSample(midR + highR + eR * kFeedback));
                pOut[f * 2] = pIn[f * 2] + eL;
                pOut[f * 2 + 1] = pIn[f * 2 + 1] + eR;
                peak = std::max(peak, std::max(std::abs(eL), std::abs(eR)));
            }
            pState->prevSend = midTarget;
            pState->prevSendHigh = highTarget;
        }
        pState->tailSilent = peak < kSilentTail;
    }
    // End of AI-generated text.

    if (enableState == EffectEnableState::Disabling) {
        pState->clear();
    }
}

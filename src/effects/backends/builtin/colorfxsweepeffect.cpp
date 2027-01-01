#include "effects/backends/builtin/colorfxsweepeffect.h"

#include "engine/effects/engineeffectparameter.h"
#include "util/sample.h"

namespace {
// Gate (left): the threshold rises with the knob; below it the gain drops
// steeply, so only the hits come through. Fast attack, short release.
constexpr CSAMPLE kGateMaxThreshold = 0.35f;
constexpr double kAttackSeconds = 0.002;
constexpr double kReleaseSeconds = 0.06;
// Band-pass (right): fixed centre, Q rising as the band narrows.
constexpr double kBandHz = 1100.0;
// AI-generated (Claude Code). Start of AI-generated text.
// Choice: the widest band-pass has Q 0.5 (it was 0.7), and the band-pass
// comes in over the first 25 % of the turn, the gate over the first 5 %.
constexpr double kMinQ = 0.5;
constexpr double kBandFadeSpan = 0.25;
constexpr double kGateFadeSpan = 0.05;
// End of AI-generated text.
constexpr double kMaxQ = 12.0;
} // namespace

// static
QString ColorFxSweepEffect::getId() {
    return QStringLiteral("org.mixtwo.colorfx.sweep");
}

// static
EffectManifestPointer ColorFxSweepEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    colorfx::setCommonManifest(pManifest,
            getId(),
            QStringLiteral("SWEEP"),
            QObject::tr("Left: a gate. Right: a band-pass filter."),
            QObject::tr("Left: a gate makes the sound tighter with less "
                        "volume. Right: the band-pass filter narrows."));
    return pManifest;
}

void ColorFxSweepEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pColor = parameters.value("color");
}

void ColorFxSweepEffect::processChannel(ColorFxSweepState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(groupFeatures);
    // AI-generated (Claude Code). Start of AI-generated text.
    // The knob is smoothed and the band-pass is set once per block of
    // colorfx::kBlockFrames frames. The effect comes in from the centre: the
    // gate over kGateFadeSpan of the turn, the band-pass over kBandFadeSpan
    // (its widest setting is already far from the dry sound). With the knob
    // at rest in the centre, the output is the input, sample for sample.
    const double target = m_pColor->value();
    const double sampleRate = engineParameters.sampleRate();
    const int frames = engineParameters.framesPerBuffer();
    const bool targetAtCentre = std::abs(target - 0.5) * 2.0 <= colorfx::kDeadZone;

    if (targetAtCentre && pState->knob.atCentre() && pState->prevWet == 0) {
        SampleUtil::copy(pOutput, pInput, engineParameters.samplesPerBuffer());
        pState->band.clear();
        pState->envelope = 0;
        pState->gateGain = 1;
    } else {
        const CSAMPLE attack = static_cast<CSAMPLE>(
                1.0 - std::exp(-1.0 / (kAttackSeconds * sampleRate)));
        const CSAMPLE release = static_cast<CSAMPLE>(
                1.0 - std::exp(-1.0 / (kReleaseSeconds * sampleRate)));
        for (int start = 0; start < frames; start += colorfx::kBlockFrames) {
            const int n = std::min(colorfx::kBlockFrames, frames - start);
            const colorfx::Turn t = colorfx::turn(pState->knob.step(target, n, sampleRate));
            if (t.right != pState->prevRight) {
                // The other side starts from rest; the knob is in the dead
                // zone here, so nothing of it is heard.
                pState->band.clear();
                pState->envelope = 0;
                pState->gateGain = 1;
                pState->prevRight = t.right;
            }
            const CSAMPLE* pIn = pInput + start * 2;
            CSAMPLE* pOut = pOutput + start * 2;
            const double wet = colorfx::wetWeight(
                    t.amount, t.right ? kBandFadeSpan : kGateFadeSpan);
            const CSAMPLE w0 = pState->prevWet;
            const CSAMPLE dw = (static_cast<CSAMPLE>(wet) - w0) / n;
            if (t.right) {
                const double q = kMinQ * std::pow(kMaxQ / kMinQ, t.amount);
                pState->band.set(colorfx::Biquad::Type::BandPass, kBandHz, q, sampleRate);
                // A band-pass loses level as it narrows; make up some of it.
                const CSAMPLE makeup = static_cast<CSAMPLE>(1.0 + 0.5 * t.amount);
                for (int f = 0; f < n; ++f) {
                    const CSAMPLE x0 = pIn[f * 2];
                    const CSAMPLE x1 = pIn[f * 2 + 1];
                    CSAMPLE l = x0;
                    CSAMPLE r = x1;
                    pState->band.run(&l, &r);
                    const CSAMPLE w = w0 + dw * (f + 1);
                    pOut[f * 2] = x0 + w * (l * makeup - x0);
                    pOut[f * 2 + 1] = x1 + w * (r * makeup - x1);
                }
            } else {
                const CSAMPLE threshold = kGateMaxThreshold * static_cast<CSAMPLE>(t.amount);
                for (int f = 0; f < n; ++f) {
                    const CSAMPLE l = pIn[f * 2];
                    const CSAMPLE r = pIn[f * 2 + 1];
                    const CSAMPLE peak = std::max(std::abs(l), std::abs(r));
                    pState->envelope += (peak - pState->envelope) *
                            (peak > pState->envelope ? attack : release);
                    // Below the threshold the gain falls off as the square
                    // of the shortfall: tighter the farther left the knob is.
                    CSAMPLE gainTarget = 1.0f;
                    if (pState->envelope < threshold) {
                        const CSAMPLE ratio = pState->envelope / threshold;
                        gainTarget = ratio * ratio;
                    }
                    pState->gateGain += (gainTarget - pState->gateGain) *
                            (gainTarget > pState->gateGain ? attack : release);
                    const CSAMPLE w = w0 + dw * (f + 1);
                    pOut[f * 2] = l + w * (l * pState->gateGain - l);
                    pOut[f * 2 + 1] = r + w * (r * pState->gateGain - r);
                }
            }
            pState->prevWet = static_cast<CSAMPLE>(wet);
        }
    }
    // End of AI-generated text.

    if (enableState == EffectEnableState::Disabling) {
        pState->clear();
    }
}

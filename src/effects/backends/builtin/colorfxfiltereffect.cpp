#include "effects/backends/builtin/colorfxfiltereffect.h"

#include "engine/effects/engineeffectparameter.h"
#include "util/rampingvalue.h"
#include "util/sample.h"

namespace {
// FILTER: the low-pass sweeps down to, and the high-pass up to, these.
constexpr double kLpfTopHz = 18000.0;
constexpr double kLpfBottomHz = 90.0;
constexpr double kHpfBottomHz = 30.0;
constexpr double kHpfTopHz = 9000.0;
constexpr double kFilterQ = 1.1; // the DJM's resonance at its default
// High-pass side only (owner, 2026-11-02): the resonance rises as the knob
// nears the top, peaks at kHpfPeakAt of the travel, and is back to flat
// at the end, so the sweep hisses on the way up without a shriek at the top.
constexpr double kHpfPeakQ = 3.6;
constexpr double kHpfPeakAt = 0.85;
constexpr double kHpfPeakWidth = 0.22; // half-width of the hump

double highPassQ(double amount) {
    const double d = std::abs(amount - kHpfPeakAt) / kHpfPeakWidth;
    if (d >= 1.0) {
        return kFilterQ;
    }
    const double hump = 0.5 + 0.5 * std::cos(M_PI * d);
    return kFilterQ + (kHpfPeakQ - kFilterQ) * hump;
}
// NOISE: the noise's own filter sweeps between these; level at the ends.
constexpr double kNoiseLowHz = 150.0;
constexpr double kNoiseHighHz = 12000.0;
constexpr CSAMPLE_GAIN kNoiseLevel = 0.35f;
// AI-generated (Claude Code). Start of AI-generated text.
// Choice: the effect comes in over the first 5 % of the turn.
constexpr double kFadeSpan = 0.05;
// End of AI-generated text.
} // namespace

template<bool Noise>
QString ColorFxFilterEffect<Noise>::getId() {
    return Noise ? QStringLiteral("org.mixtwo.colorfx.noise")
                 : QStringLiteral("org.mixtwo.colorfx.filter");
}

template<bool Noise>
EffectManifestPointer ColorFxFilterEffect<Noise>::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    if (Noise) {
        colorfx::setCommonManifest(pManifest,
                getId(),
                QStringLiteral("NOISE"),
                QObject::tr("The effect mixes filtered white noise into the sound."),
                QObject::tr("Left: the noise filter's cutoff goes down. "
                            "Right: it goes up. Farther from the centre is louder."));
    } else {
        colorfx::setCommonManifest(pManifest,
                getId(),
                QStringLiteral("FILTER"),
                QObject::tr("The sound passes through a filter."),
                QObject::tr("Left: the low-pass cutoff goes down. "
                            "Right: the high-pass cutoff goes up."));
    }
    return pManifest;
}

template<bool Noise>
void ColorFxFilterEffect<Noise>::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pColor = parameters.value("color");
}

template<bool Noise>
void ColorFxFilterEffect<Noise>::processChannel(ColorFxFilterState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(groupFeatures);
    // AI-generated (Claude Code). Start of AI-generated text.
    // The knob is smoothed and the coefficients are set once per block of
    // colorfx::kBlockFrames frames. The effect comes in from the centre over
    // kFadeSpan of the turn. With the knob at rest in the centre, the
    // output is the input, sample for sample.
    const double target = m_pColor->value();
    const double sampleRate = engineParameters.sampleRate();
    const int frames = engineParameters.framesPerBuffer();
    const bool targetAtCentre = std::abs(target - 0.5) * 2.0 <= colorfx::kDeadZone;
    const bool silentBefore = Noise ? pState->prevGain == 0 : pState->prevWet == 0;

    if (targetAtCentre && pState->knob.atCentre() && silentBefore) {
        SampleUtil::copy(pOutput, pInput, engineParameters.samplesPerBuffer());
        pState->filter.clear();
    } else {
        for (int start = 0; start < frames; start += colorfx::kBlockFrames) {
            const int n = std::min(colorfx::kBlockFrames, frames - start);
            const colorfx::Turn t = colorfx::turn(pState->knob.step(target, n, sampleRate));
            if (t.right != pState->prevRight) {
                // The other side: a new filter type, started from rest. The
                // knob is in the dead zone here, so nothing of it is heard.
                pState->filter.clear();
                pState->prevRight = t.right;
            }
            const double wet = colorfx::wetWeight(t.amount, kFadeSpan);
            const CSAMPLE* pIn = pInput + start * 2;
            CSAMPLE* pOut = pOutput + start * 2;
            if (Noise) {
                // Left: low-pass coming down from the top. Right: high-pass
                // going up.
                if (t.right) {
                    pState->filter.set(colorfx::Biquad::Type::HighPass,
                            colorfx::sweepHz(kNoiseLowHz, kNoiseHighHz, t.amount),
                            0.9,
                            sampleRate);
                } else {
                    pState->filter.set(colorfx::Biquad::Type::LowPass,
                            colorfx::sweepHz(kNoiseHighHz, kNoiseLowHz, t.amount),
                            0.9,
                            sampleRate);
                }
                const CSAMPLE_GAIN gain = kNoiseLevel *
                        static_cast<CSAMPLE_GAIN>(t.amount * wet);
                const RampingValue<CSAMPLE_GAIN> level(pState->prevGain, gain, n);
                std::uniform_real_distribution<float> white(-1.0f, 1.0f);
                for (int f = 0; f < n; ++f) {
                    CSAMPLE nL = white(pState->rng);
                    CSAMPLE nR = white(pState->rng);
                    pState->filter.run(&nL, &nR);
                    const CSAMPLE_GAIN g = level.getNth(f);
                    // No clamp: the dry sound passes unchanged.
                    pOut[f * 2] = pIn[f * 2] + nL * g;
                    pOut[f * 2 + 1] = pIn[f * 2 + 1] + nR * g;
                }
                pState->prevGain = gain;
            } else {
                if (t.right) {
                    pState->filter.set(colorfx::Biquad::Type::HighPass,
                            colorfx::sweepHz(kHpfBottomHz, kHpfTopHz, t.amount),
                            highPassQ(t.amount),
                            sampleRate);
                } else {
                    pState->filter.set(colorfx::Biquad::Type::LowPass,
                            colorfx::sweepHz(kLpfTopHz, kLpfBottomHz, t.amount),
                            kFilterQ,
                            sampleRate);
                }
                const CSAMPLE w0 = pState->prevWet;
                const CSAMPLE dw = (static_cast<CSAMPLE>(wet) - w0) / n;
                for (int f = 0; f < n; ++f) {
                    const CSAMPLE x0 = pIn[f * 2];
                    const CSAMPLE x1 = pIn[f * 2 + 1];
                    CSAMPLE l = x0;
                    CSAMPLE r = x1;
                    pState->filter.run(&l, &r);
                    const CSAMPLE w = w0 + dw * (f + 1);
                    pOut[f * 2] = x0 + w * (l - x0);
                    pOut[f * 2 + 1] = x1 + w * (r - x1);
                }
                pState->prevWet = static_cast<CSAMPLE>(wet);
            }
        }
    }
    // End of AI-generated text.

    if (enableState == EffectEnableState::Disabling) {
        pState->clear();
    }
}

template class ColorFxFilterEffect<false>;
template class ColorFxFilterEffect<true>;

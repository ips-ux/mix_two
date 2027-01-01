// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/backends/builtin/beatfxfiltereffect.h"

#include "effects/backends/builtin/beatfxflangereffect.h"
#include "engine/effects/engineeffectparameter.h"
#include "util/rampingvalue.h"
#include "util/sample.h"

namespace {
constexpr double kFilterTopHz = 12000.0;
constexpr double kFilterBottomHz = 150.0;
constexpr double kFilterQ = 0.9;
// The cutoff moves at most this fast after a new BEAT value (as PHASER).
constexpr double kFilterMaxOctavesPerSecond = 500.0;
// From this LEVEL/DEPTH on, HELIX freezes its loop.
constexpr CSAMPLE_GAIN kHelixFreezeDepth = 0.98f;
} // namespace

// ---- FILTER ----

// static
QString BeatFxFilterEffect::getId() {
    return QStringLiteral("org.mixtwo.beatfx.filter");
}

// static
EffectManifestPointer BeatFxFilterEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    beatfx::setCommonManifest(pManifest,
            getId(),
            QStringLiteral("FILTER"),
            QObject::tr("A filter whose frequency sweeps once per beat fraction."));
    pManifest->setAddDryToWet(false);
    beatfx::addWideBeatParameter(pManifest);
    beatfx::addDepthParameter(pManifest,
            QObject::tr("Counterclockwise: the original sound only. "
                        "Clockwise: a deeper sweep."));
    return pManifest;
}

void BeatFxFilterEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pBeat = parameters.value("beat");
    m_pDepth = parameters.value("depth");
}

void BeatFxFilterEffect::processChannel(BeatFxFilterState* pState,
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
    const double depth = std::clamp(m_pDepth->value(), 0.0, 1.0);
    // The sweep span in octaves below the top.
    const double spanOctaves = depth * std::log2(kFilterTopHz / kFilterBottomHz);
    // A short range near DEPTH 0 crossfades from the original sound, so
    // DEPTH 0 is the original sound exactly.
    const auto mixTarget = static_cast<CSAMPLE_GAIN>(std::min(1.0, depth * 4.0));
    const RampingValue<CSAMPLE_GAIN> mix(pState->prevMix, mixTarget, frames);
    for (int f = 0; f < frames; ++f) {
        const double tri = 1.0 - std::abs(2.0 * phase - 1.0);
        phase += 1.0 / cycleFrames;
        if (phase >= 1.0) {
            phase -= 1.0;
        }
        const double octaves = pState->cutoffSlew.next(
                tri * spanOctaves, kFilterMaxOctavesPerSecond / sampleRate);
        pState->svf.set(kFilterTopHz * std::exp2(-octaves), kFilterQ, sampleRate);
        CSAMPLE l = pInput[f * 2];
        CSAMPLE r = pInput[f * 2 + 1];
        pState->svf.process(beatfx::Svf::Mode::LowPass, &l, &r);
        const CSAMPLE_GAIN m = mix.getNth(f);
        pOutput[f * 2] = pInput[f * 2] * (1 - m) + l * m;
        pOutput[f * 2 + 1] = pInput[f * 2 + 1] * (1 - m) + r * m;
    }
    pState->phase = phase;
    beatfx::fadeWetToDry(pInput, pOutput, frames, enableState);
    if (enableState == EffectEnableState::Disabling) {
        pState->clear();
    } else {
        pState->prevMix = mixTarget;
    }
}

// ---- HELIX ----

// static
QString BeatFxHelixEffect::getId() {
    return QStringLiteral("org.mixtwo.beatfx.helix");
}

// static
EffectManifestPointer BeatFxHelixEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    beatfx::setCommonManifest(pManifest,
            getId(),
            QStringLiteral("HELIX"),
            QObject::tr("The sound repeats at the beat fraction. New sound "
                        "overlays the repeats."));
    beatfx::addBeatParameter(pManifest);
    beatfx::addDepthParameter(pManifest,
            QObject::tr("How much the repeats keep. All the way clockwise "
                        "freezes them."));
    return pManifest;
}

void BeatFxHelixEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pBeat = parameters.value("beat");
    m_pDepth = parameters.value("depth");
}

void BeatFxHelixEffect::processChannel(BeatFxHelixState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double sampleRate = engineParameters.sampleRate();
    const int frames = engineParameters.framesPerBuffer();
    const double seconds = beatfx::beatFraction(m_pBeat->value()) * beatfx::beatSeconds(groupFeatures);
    const double maxFrames = pState->line.frames() - 2;
    pState->tap.beginBuffer(std::min(seconds * sampleRate, maxFrames), frames, sampleRate);
    const auto depth = static_cast<CSAMPLE_GAIN>(m_pDepth->value());
    const CSAMPLE_GAIN overlayTarget = depth >= kHelixFreezeDepth ? 1.0f : depth;
    const RampingValue<CSAMPLE_GAIN> overlay(pState->prevOverlay, overlayTarget, frames);
    // The repeats fade in at on, so the first loop starts without a step.
    const RampingValue<CSAMPLE_GAIN> wet(pState->prevWet, 1.0f, frames);
    const int seamFrames = beatfx::framesFor(64.0 / 48000.0, sampleRate);
    for (int f = 0; f < frames; ++f) {
        CSAMPLE loopL, loopR;
        pState->tap.read(pState->line, &loopL, &loopR);
        // The first loop after ON records the input. Its last 1.3 ms blend
        // into the loop start, so the frozen loop has no seam click.
        const int loopFrames = static_cast<int>(pState->tap.current());
        CSAMPLE_GAIN keep = overlay.getNth(f);
        if (pState->filled < loopFrames) {
            const int left = loopFrames - pState->filled;
            keep *= left > seamFrames
                    ? 0.0f
                    : 1.0f - static_cast<CSAMPLE_GAIN>(left) / seamFrames;
            ++pState->filled;
        }
        pState->line.write(
                beatfx::softLimit(pInput[f * 2] * (1 - keep) + loopL * keep),
                beatfx::softLimit(pInput[f * 2 + 1] * (1 - keep) + loopR * keep));
        const CSAMPLE_GAIN w = wet.getNth(f);
        pOutput[f * 2] = loopL * w;
        pOutput[f * 2 + 1] = loopR * w;
    }
    if (enableState == EffectEnableState::Disabling) {
        SampleUtil::applyRampingGain(pOutput, 1.0, 0.0, engineParameters.samplesPerBuffer());
        pState->clear();
    } else {
        pState->prevOverlay = overlayTarget;
        pState->prevWet = 1.0f;
    }
}
// End of AI-generated text.

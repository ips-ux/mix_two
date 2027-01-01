// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/backends/builtin/beatfxreverseeffect.h"

#include "engine/effects/engineeffectparameter.h"
#include "util/rampingvalue.h"
#include "util/sample.h"

namespace {
// The shortest REV ROLL loop: 128 frames at 48 kHz.
constexpr double kMinLoopSeconds = 128.0 / 48000.0;
// REV DELAY: the repeats fade by this much each time.
constexpr CSAMPLE_GAIN kRevDelayFeedback = 0.3f;
} // namespace

// ---- REV ROLL ----

// static
QString BeatFxRevRollEffect::getId() {
    return QStringLiteral("org.mixtwo.beatfx.revroll");
}

// static
EffectManifestPointer BeatFxRevRollEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    beatfx::setCommonManifest(pManifest,
            getId(),
            QStringLiteral("REV ROLL"),
            QObject::tr("Records the sound when the effect turns on and "
                        "repeats it backward at the beat fraction."));
    pManifest->setAddDryToWet(false);
    beatfx::addBeatParameter(pManifest);
    beatfx::addDepthParameter(pManifest,
            QObject::tr("Balance between the original sound and the roll"));
    return pManifest;
}

void BeatFxRevRollEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pBeat = parameters.value("beat");
    m_pDepth = parameters.value("depth");
}

void BeatFxRevRollEffect::processChannel(BeatFxRollState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double sampleRate = engineParameters.sampleRate();
    const double seconds = beatfx::beatFraction(m_pBeat->value()) * beatfx::beatSeconds(groupFeatures);
    // At most one frame less than the buffer: the first pass records one
    // frame past the loop before the backward pass starts.
    const int wantFrames = std::clamp(static_cast<int>(seconds * sampleRate),
            beatfx::framesFor(kMinLoopSeconds, sampleRate),
            pState->maxFrames - 1);
    if (enableState == EffectEnableState::Enabling) {
        pState->clear();
    }
    // A new BEAT step ends the pass that plays now; the next pass has the
    // new length. A tempo change waits for the next pass.
    const int beatIndex = static_cast<int>(std::lround(m_pBeat->value()));
    if (pState->loopFrames == 0) {
        pState->loopFrames = wantFrames;
        pState->beatIndex = beatIndex;
    } else if (beatIndex != pState->beatIndex) {
        pState->loopFrames = wantFrames;
        pState->beatIndex = beatIndex;
        pState->pendingLoopFrames = 0;
        if (pState->looping) {
            pState->position = pState->passFrames;
        }
    } else if (wantFrames != pState->loopFrames) {
        pState->pendingLoopFrames = wantFrames;
    }

    const auto depth = static_cast<CSAMPLE_GAIN>(m_pDepth->value());
    const int frames = engineParameters.framesPerBuffer();
    const RampingValue<CSAMPLE_GAIN> mix(pState->prevDepth, depth, frames);
    for (int f = 0; f < frames; ++f) {
        const CSAMPLE inL = pInput[f * 2];
        const CSAMPLE inR = pInput[f * 2 + 1];
        if (pState->recorded < pState->maxFrames) {
            pState->buffer[pState->recorded * 2] = inL;
            pState->buffer[pState->recorded * 2 + 1] = inR;
            ++pState->recorded;
        }
        CSAMPLE rollL, rollR;
        if (!pState->looping && pState->recorded <= pState->loopFrames) {
            // The first pass plays the input while it is recorded: frames 0
            // to loopFrames - 1, so the backward pass starts exactly one
            // loop after ON.
            rollL = inL;
            rollR = inR;
        } else {
            if (!pState->looping || pState->position >= pState->passFrames) {
                // A pass starts at the end of the recording and goes back.
                // The first one starts on the frame heard last, so it joins
                // without a step; later ones jump and use the declicker.
                if (pState->looping) {
                    pState->jumped = true;
                }
                pState->looping = true;
                if (pState->pendingLoopFrames > 0) {
                    pState->loopFrames = pState->pendingLoopFrames;
                    pState->pendingLoopFrames = 0;
                }
                pState->passFrames = std::min(pState->loopFrames, pState->recorded);
                pState->position = 0;
            }
            const int index = pState->passFrames - 1 - pState->position;
            rollL = pState->buffer[index * 2];
            rollR = pState->buffer[index * 2 + 1];
            ++pState->position;
        }
        if (pState->jumped) {
            pState->declicker.jump(pState->lastRollLeft, pState->lastRollRight, rollL, rollR);
            pState->jumped = false;
        }
        pState->declicker.apply(&rollL, &rollR, sampleRate);
        pState->lastRollLeft = rollL;
        pState->lastRollRight = rollR;
        const CSAMPLE_GAIN m = mix.getNth(f);
        pOutput[f * 2] = inL * (1 - m) + rollL * m;
        pOutput[f * 2 + 1] = inR * (1 - m) + rollR * m;
    }
    // Fade to the original sound at off, so the roll does not stop with a
    // click.
    beatfx::fadeWetToDry(pInput, pOutput, frames, enableState);
    if (enableState == EffectEnableState::Disabling) {
        pState->clear();
    } else {
        pState->prevDepth = depth;
    }
}

// ---- REV DELAY ----

// static
QString BeatFxRevDelayEffect::getId() {
    return QStringLiteral("org.mixtwo.beatfx.revdelay");
}

// static
EffectManifestPointer BeatFxRevDelayEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    beatfx::setCommonManifest(pManifest,
            getId(),
            QStringLiteral("REV DELAY"),
            QObject::tr("A delay whose repeats play backward."));
    beatfx::addBeatParameter(pManifest);
    beatfx::addDepthParameter(pManifest,
            QObject::tr("Balance between the original sound and the repeats"));
    return pManifest;
}

void BeatFxRevDelayEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pBeat = parameters.value("beat");
    m_pDepth = parameters.value("depth");
}

void BeatFxRevDelayEffect::processChannel(BeatFxRevDelayState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double sampleRate = engineParameters.sampleRate();
    const int frames = engineParameters.framesPerBuffer();
    const double seconds = beatfx::beatFraction(m_pBeat->value()) * beatfx::beatSeconds(groupFeatures);
    // A head reads up to two windows back.
    const double target = std::clamp(seconds * sampleRate,
            64.0,
            (pState->line.frames() - 4) / 2.0);
    const auto depth = static_cast<CSAMPLE_GAIN>(m_pDepth->value());
    const RampingValue<CSAMPLE_GAIN> wet(pState->prevDepth, depth, frames);
    double phase = pState->phase;
    for (int f = 0; f < frames; ++f) {
        CSAMPLE wetL = 0;
        CSAMPLE wetR = 0;
        for (int h = 0; h < 2; ++h) {
            double share = phase + 0.5 * h;
            share -= std::floor(share);
            if (pState->headFrames[h] <= 0 || share < pState->lastShare[h]) {
                pState->headFrames[h] = target;
            }
            pState->lastShare[h] = share;
            // The read point moves back one frame while the input moves on
            // one: the delay grows by 2 per frame.
            const double delay = 1.0 + 2.0 * share * pState->headFrames[h];
            const double s = std::sin(M_PI * share);
            const auto gain = static_cast<CSAMPLE>(s * s);
            CSAMPLE l, r;
            pState->line.read(delay, &l, &r);
            wetL += l * gain;
            wetR += r * gain;
        }
        pState->line.write(beatfx::softLimit(pInput[f * 2] + wetL * kRevDelayFeedback),
                beatfx::softLimit(pInput[f * 2 + 1] + wetR * kRevDelayFeedback));
        phase += 1.0 / target;
        phase -= std::floor(phase);
        // The engine adds the original sound.
        const CSAMPLE_GAIN w = wet.getNth(f);
        pOutput[f * 2] = wetL * w;
        pOutput[f * 2 + 1] = wetR * w;
    }
    pState->phase = phase;
    if (enableState == EffectEnableState::Disabling) {
        SampleUtil::applyRampingGain(pOutput, 1.0, 0.0, engineParameters.samplesPerBuffer());
        pState->clear();
    } else {
        pState->prevDepth = depth;
    }
}
// End of AI-generated text.

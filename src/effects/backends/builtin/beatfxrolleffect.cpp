#include "effects/backends/builtin/beatfxrolleffect.h"

#include "engine/effects/engineeffectparameter.h"
#include "util/rampingvalue.h"
#include "util/sample.h"

namespace {
// AI-generated (Claude Code). Start of AI-generated text.
// The crossfade at the start of each pass, so the repeats do not click: 64
// frames at 48 kHz, given in seconds so that it is the same at every sample
// rate.
constexpr double kSeamSeconds = 64.0 / 48000.0;
// End of AI-generated text.
} // namespace

template<bool Slip>
QString BeatFxRollEffect<Slip>::getId() {
    return Slip ? QStringLiteral("org.mixtwo.beatfx.sliproll")
                : QStringLiteral("org.mixtwo.beatfx.roll");
}

template<bool Slip>
EffectManifestPointer BeatFxRollEffect<Slip>::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    beatfx::setCommonManifest(pManifest,
            getId(),
            Slip ? QStringLiteral("SLIP ROLL") : QStringLiteral("ROLL"),
            Slip ? QObject::tr("Records the sound when the effect turns on and "
                               "repeats it at the beat fraction. A new beat "
                               "fraction records again.")
                 : QObject::tr("Records the sound when the effect turns on and "
                               "repeats it at the beat fraction."));
    pManifest->setAddDryToWet(false);
    beatfx::addBeatParameter(pManifest);
    beatfx::addDepthParameter(pManifest,
            QObject::tr("Balance between the original sound and the roll"));
    return pManifest;
}

template<bool Slip>
void BeatFxRollEffect<Slip>::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pBeat = parameters.value("beat");
    m_pDepth = parameters.value("depth");
}

template<bool Slip>
void BeatFxRollEffect<Slip>::processChannel(BeatFxRollState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double sampleRate = engineParameters.sampleRate();
    const int seamFrames = beatfx::framesFor(kSeamSeconds, sampleRate);
    const double seconds = beatfx::beatFraction(m_pBeat->value()) * beatfx::beatSeconds(groupFeatures);
    int wantFrames = static_cast<int>(seconds * sampleRate);
    // AI-generated (Claude Code). Start of AI-generated text.
    // Room after the loop end for the crossfade at the start of a pass.
    if (wantFrames > pState->maxFrames - seamFrames) {
        wantFrames = pState->maxFrames - seamFrames;
    }
    // End of AI-generated text.
    if (wantFrames < seamFrames * 2) {
        wantFrames = seamFrames * 2;
    }

    if (enableState == EffectEnableState::Enabling) {
        pState->clear();
    }
    // AI-generated (Claude Code). Start of AI-generated text.
    // A new BEAT step records again (SLIP ROLL) or ends a pass that is now
    // too long (ROLL). A tempo change (the same step, a new frame count)
    // only scales the loop, and only when the next pass starts, so sync
    // nudges and the tempo fader neither restart the roll nor move the
    // crossfade inside a pass.
    const int beatIndex = static_cast<int>(std::lround(m_pBeat->value()));
    if (pState->loopFrames == 0) {
        pState->loopFrames = wantFrames;
        pState->beatIndex = beatIndex;
    } else if (beatIndex != pState->beatIndex) {
        if (Slip) {
            // SLIP ROLL: a new beat fraction records again.
            pState->recorded = 0;
            pState->position = 0;
            pState->looping = false;
            pState->jumped = true;
        } else if (pState->position >= wantFrames) {
            // ROLL: the next frame starts a new pass, with the crossfade.
            pState->position = wantFrames;
        }
        pState->loopFrames = wantFrames;
        pState->beatIndex = beatIndex;
        pState->pendingLoopFrames = 0;
    } else if (wantFrames != pState->loopFrames) {
        pState->pendingLoopFrames = wantFrames;
    } else {
        pState->pendingLoopFrames = 0;
    }
    // End of AI-generated text.

    const auto depth = static_cast<CSAMPLE_GAIN>(m_pDepth->value());
    const RampingValue<CSAMPLE_GAIN> mix(pState->prevDepth, depth, engineParameters.framesPerBuffer());
    const int frames = engineParameters.framesPerBuffer();
    for (int f = 0; f < frames; ++f) {
        const CSAMPLE inL = pInput[f * 2];
        const CSAMPLE inR = pInput[f * 2 + 1];
        CSAMPLE rollL, rollR;
        if (pState->recorded < pState->maxFrames) {
            // Still recording (ROLL keeps recording past the loop length so
            // a longer beat fraction has sound to repeat).
            pState->buffer[pState->recorded * 2] = inL;
            pState->buffer[pState->recorded * 2 + 1] = inR;
            ++pState->recorded;
        }
        // AI-generated (Claude Code). Start of AI-generated text.
        if (!pState->looping && pState->recorded <= pState->loopFrames) {
            // The first pass through plays the input while it is recorded:
            // frames 0 to loopFrames - 1, so the first repeat starts exactly
            // one loop after ON.
            rollL = inL;
            rollR = inR;
            pState->lastIndex = pState->recorded - 1;
        } else {
            if (!pState->looping || pState->position >= pState->loopFrames) {
                // A pass starts: take a new length after a tempo change,
                // and crossfade from the sound that would have followed.
                pState->looping = true;
                if (pState->pendingLoopFrames > 0) {
                    pState->loopFrames = pState->pendingLoopFrames;
                    pState->pendingLoopFrames = 0;
                }
                pState->fadeFrom = pState->lastIndex + 1;
                pState->fadeCount = 0;
                pState->position = 0;
            }
            const int p = pState->position;
            rollL = pState->buffer[p * 2];
            rollR = pState->buffer[p * 2 + 1];
            if (pState->fadeCount < seamFrames) {
                const int source = pState->fadeFrom + pState->fadeCount;
                if (source >= 0 && source < pState->recorded) {
                    const CSAMPLE t = static_cast<CSAMPLE>(pState->fadeCount + 1) / seamFrames;
                    rollL = rollL * t + pState->buffer[source * 2] * (1 - t);
                    rollR = rollR * t + pState->buffer[source * 2 + 1] * (1 - t);
                }
                ++pState->fadeCount;
            }
            pState->lastIndex = p;
            ++pState->position;
        }
        // A new recording: no step.
        if (pState->jumped) {
            pState->declicker.jump(pState->lastRollLeft, pState->lastRollRight, rollL, rollR);
            pState->jumped = false;
        }
        pState->declicker.apply(&rollL, &rollR, sampleRate);
        pState->lastRollLeft = rollL;
        pState->lastRollRight = rollR;
        // End of AI-generated text.
        const CSAMPLE_GAIN m = mix.getNth(f);
        pOutput[f * 2] = inL * (1 - m) + rollL * m;
        pOutput[f * 2 + 1] = inR * (1 - m) + rollR * m;
    }

    // AI-generated (Claude Code). Start of AI-generated text.
    // Fade to the original sound at off, so the roll does not stop with a
    // click.
    // End of AI-generated text.
    beatfx::fadeWetToDry(pInput, pOutput, frames, enableState);
    if (enableState == EffectEnableState::Disabling) {
        pState->clear();
    } else {
        pState->prevDepth = depth;
    }
}

template class BeatFxRollEffect<false>;
template class BeatFxRollEffect<true>;

// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/backends/builtin/beatfxstretcheffect.h"

#include "engine/effects/engineeffectparameter.h"
#include "util/rampingvalue.h"
#include "util/sample.h"

// static
QString BeatFxStretchEffect::getId() {
    return QStringLiteral("org.mixtwo.beatfx.stretch");
}

// static
EffectManifestPointer BeatFxStretchEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    beatfx::setCommonManifest(pManifest,
            getId(),
            QStringLiteral("STRETCH"),
            QObject::tr("Records the sound of the beat fraction when the effect "
                        "turns on and loops it at half speed, with the pitch kept."));
    pManifest->setAddDryToWet(false);
    beatfx::addBeatParameter(pManifest);
    beatfx::addDepthParameter(pManifest,
            QObject::tr("Balance between the original sound and the stretched sound"));
    return pManifest;
}

void BeatFxStretchEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pBeat = parameters.value("beat");
    m_pDepth = parameters.value("depth");
}

void BeatFxStretchEffect::processChannel(BeatFxStretchState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double sampleRate = engineParameters.sampleRate();
    if (enableState == EffectEnableState::Enabling) {
        pState->clear();
    }
    const double seconds = beatfx::beatFraction(m_pBeat->value()) * beatfx::beatSeconds(groupFeatures);
    // A new BEAT value or tempo changes the loop length at once: the start
    // point of the next grains wraps, and the grains crossfade the join.
    pState->loopFrames = std::clamp(static_cast<int>(seconds * sampleRate), 64, pState->maxFrames);
    // The grain is at most the loop (and even, so half a grain is exact).
    const int grainFrames = std::max(4,
                                    std::min(static_cast<int>(BeatFxStretchState::kGrainSeconds *
                                                     sampleRate),
                                            pState->loopFrames)) &
            ~1;
    const int hop = grainFrames / 2;
    if (!pState->started) {
        // At ON the first grain is the live input (it reads the frame that
        // comes in, at its full gain, and fades out), and the second one
        // starts the stretched sound at the recording start. So the sound
        // does not dip at ON.
        pState->grains[0] = {-hop, hop, grainFrames};
        pState->grains[1] = {0, 0, grainFrames};
        pState->sinceGrain = 0;
        pState->readPosition = 0;
        pState->started = true;
    }

    const auto depth = static_cast<CSAMPLE_GAIN>(m_pDepth->value());
    const int frames = engineParameters.framesPerBuffer();
    const RampingValue<CSAMPLE_GAIN> mix(pState->prevDepth, depth, frames);
    const CSAMPLE* pBuffer = pState->buffer.data();
    for (int f = 0; f < frames; ++f) {
        const CSAMPLE inL = pInput[f * 2];
        const CSAMPLE inR = pInput[f * 2 + 1];
        if (pState->recorded < pState->capacity) {
            pState->buffer[pState->recorded * 2] = inL;
            pState->buffer[pState->recorded * 2 + 1] = inR;
            ++pState->recorded;
        }
        // The start point moves at half speed through the loop.
        pState->readPosition += 0.5;
        if (pState->readPosition >= pState->loopFrames) {
            pState->readPosition -= pState->loopFrames;
        }
        if (++pState->sinceGrain >= hop) {
            // A new grain replaces the one that has ended.
            pState->sinceGrain = 0;
            auto& old = pState->grains[0].age >= pState->grains[0].length ? pState->grains[0]
                                                                          : pState->grains[1];
            old = {static_cast<int>(pState->readPosition), 0, grainFrames};
        }
        CSAMPLE stretchL = 0;
        CSAMPLE stretchR = 0;
        for (auto& grain : pState->grains) {
            if (grain.age >= grain.length) {
                continue;
            }
            const int index = grain.start + grain.age;
            if (index >= 0 && index < pState->recorded) {
                const double s = std::sin(M_PI * grain.age / grain.length);
                const auto gain = static_cast<CSAMPLE>(s * s);
                stretchL += pBuffer[index * 2] * gain;
                stretchR += pBuffer[index * 2 + 1] * gain;
            }
            ++grain.age;
        }
        const CSAMPLE_GAIN m = mix.getNth(f);
        pOutput[f * 2] = inL * (1 - m) + stretchL * m;
        pOutput[f * 2 + 1] = inR * (1 - m) + stretchR * m;
    }
    // Fade to the original sound at off, so it does not stop with a click.
    beatfx::fadeWetToDry(pInput, pOutput, frames, enableState);
    if (enableState == EffectEnableState::Disabling) {
        pState->clear();
    } else {
        pState->prevDepth = depth;
    }
}
// End of AI-generated text.

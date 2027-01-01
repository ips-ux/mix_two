// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/backends/builtin/padfxhosteffect.h"

#include <algorithm>
#include <cmath>

#include "effects/backends/builtin/beatfxcommon.h"
#include "engine/effects/engineeffectparameter.h"
#include "engine/engine.h"
#include "util/sample.h"

namespace {
// Choice: every switch of the sound (on, off, release) takes 5 ms.
constexpr double kFadeSeconds = 0.005;
// ECHO: each pass is 0.6 of the one before; the ends of each pass fade in
// 2 ms so the loop seam does not click.
constexpr CSAMPLE kEchoFeedback = 0.6f;
constexpr double kEchoSeamSeconds = 0.002;
// BACKSPIN: start speed (backwards) and the share of the length that fades.
constexpr double kSpinStartSpeed = 3.0;
constexpr double kSpinFadeShare = 0.2;
// Below this level (-100 dBFS) the echo counts as silent.
constexpr CSAMPLE kSilent = 1e-5f;

constexpr int kCommandEcho = 1;
constexpr int kCommandBrake = 2;
constexpr int kCommandSpin = 3;

const mixxx::EngineParameters& maxParameters() {
    static const mixxx::EngineParameters kParameters(
            mixxx::audio::SampleRate(releasefx::kMaxSampleRate), kMaxEngineFrames);
    return kParameters;
}

CSAMPLE moveTowards(CSAMPLE value, CSAMPLE target, CSAMPLE step) {
    if (value < target) {
        return std::min(target, value + step);
    }
    return std::max(target, value - step);
}
} // namespace

PadFxHostState::PadFxHostState(const QString& deckGroup)
        : history(static_cast<int>(releasefx::kHistorySeconds * releasefx::kMaxSampleRate)),
          brakeState(maxParameters(), releasefx::kBrakeSeconds),
          brakeOut(kMaxEngineSamples) {
    const int echoFrames = static_cast<int>(releasefx::kEchoSeconds * releasefx::kMaxSampleRate);
    for (auto& voice : echo) {
        voice.buffer = mixxx::SampleBuffer(echoFrames * 2);
        voice.buffer.clear();
    }
    if (!deckGroup.isEmpty()) {
        const QString group = PadFxHostEffect::deckGroup(deckGroup);
        pRelease = std::make_unique<PollingControlProxy>(
                ConfigKey(group, QStringLiteral("release")), ControlFlag::AllowMissingOrInvalid);
        pBeat = std::make_unique<PollingControlProxy>(
                ConfigKey(group, QStringLiteral("release_beat")),
                ControlFlag::AllowMissingOrInvalid);
    }
    const auto pManifest = BeatFxVinylBrakeEffect::getManifest();
    QMap<QString, EngineEffectParameterPointer> parameters;
    for (const auto& pParameter : pManifest->parameters()) {
        parameters.insert(pParameter->id(),
                EngineEffectParameterPointer(new EngineEffectParameter(pParameter)));
    }
    brake.loadEngineEffectParameters(parameters);
    pBrakeBeat = parameters.value(QStringLiteral("beat"));
    pBrakeDepth = parameters.value(QStringLiteral("depth"));
    if (pBrakeDepth) {
        pBrakeDepth->setValue(1.0);
    }
}

std::size_t PadFxHostState::bytes() const {
    std::size_t samples = static_cast<std::size_t>(brakeOut.size()) +
            static_cast<std::size_t>(brakeState.buffer.size());
    for (const auto& voice : echo) {
        samples += static_cast<std::size_t>(voice.buffer.size());
    }
    return sizeof(*this) + history.bytes() + samples * sizeof(CSAMPLE);
}

// static
QString PadFxHostEffect::getId() {
    return QStringLiteral("org.mixtwo.internal.padfxhost");
}

// static
QString PadFxHostEffect::deckGroup(const QString& deck) {
    return QStringLiteral("[PadFX_%1]").arg(deck);
}

// static
EffectManifestPointer PadFxHostEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    pManifest->setId(getId());
    pManifest->setName(QStringLiteral("PAD FX HOST"));
    pManifest->setShortName(QStringLiteral("PAD FX HOST"));
    pManifest->setAuthor("Mix Two");
    pManifest->setVersion("1.0");
    pManifest->setDescription(QObject::tr("Plays the Release FX of a deck."));
    pManifest->setAddDryToWet(false);
    // The host is always on and does its own fades.
    pManifest->setEffectRampsFromDry(true);
    return pManifest;
}

void PadFxHostEffect::initialize(const QSet<ChannelHandleAndGroup>& activeInputChannels,
        const QSet<ChannelHandleAndGroup>& registeredOutputChannels,
        const mixxx::EngineParameters& engineParameters) {
    Q_UNUSED(engineParameters);
    for (const auto& output : registeredOutputChannels) {
        m_outputs.append(output.handle());
    }
    for (const auto& input : activeInputChannels) {
        addStates(input.handle(), input.name());
    }
}

void PadFxHostEffect::initializeInputChannel(ChannelHandle inputChannel,
        const mixxx::EngineParameters& engineParameters) {
    Q_UNUSED(engineParameters);
    if (!hasStatesForInputChannel(inputChannel)) {
        // No group is known here: the state only passes the sound through.
        addStates(inputChannel, QString());
    }
}

void PadFxHostEffect::addStates(ChannelHandle input, const QString& group) {
    const int in = input.handle();
    if (in < 0) {
        return;
    }
    if (static_cast<int>(m_states.size()) <= in) {
        m_states.resize(in + 1);
    }
    auto& row = m_states[in];
    for (const auto& output : std::as_const(m_outputs)) {
        const int out = output.handle();
        if (out < 0) {
            continue;
        }
        if (static_cast<int>(row.size()) <= out) {
            row.resize(out + 1);
        }
        if (!row[out]) {
            row[out] = std::make_unique<PadFxHostState>(group);
        }
    }
}

void PadFxHostEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    Q_UNUSED(parameters);
}

bool PadFxHostEffect::hasStatesForInputChannel(ChannelHandle inputChannel) const {
    const int in = inputChannel.handle();
    if (in < 0 || in >= static_cast<int>(m_states.size())) {
        return false;
    }
    return std::any_of(m_states[in].begin(), m_states[in].end(), [](const auto& pState) {
        return pState != nullptr;
    });
}

PadFxHostState* PadFxHostEffect::state(
        const ChannelHandle& input, const ChannelHandle& output) const {
    const int in = input.handle();
    const int out = output.handle();
    if (in < 0 || in >= static_cast<int>(m_states.size()) || out < 0 ||
            out >= static_cast<int>(m_states[in].size())) {
        return nullptr;
    }
    return m_states[in][out].get();
}

void PadFxHostEffect::process(const ChannelHandle& inputHandle,
        const ChannelHandle& outputHandle,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(enableState);
    PadFxHostState* pState = state(inputHandle, outputHandle);
    if (!pState || !pState->pRelease) {
        SampleUtil::copy(pOutput, pInput, engineParameters.samplesPerBuffer());
        return;
    }
    processState(pState, pInput, pOutput, engineParameters, groupFeatures);
}

void PadFxHostEffect::startEcho(PadFxHostState* pState, double lengthFrames, double sampleRate) {
    // The repeats that still ring fade out; the new ones fade in.
    const int old = pState->echoCurrent;
    if (pState->echo[old].running) {
        pState->echo[old].levelTarget = 0;
    }
    const int next = 1 - old;
    auto& voice = pState->echo[next];
    const int maxFrames = std::min(static_cast<int>(voice.buffer.size() / 2),
            pState->history.frames() - 2);
    const int n = std::clamp(static_cast<int>(lengthFrames), 1, maxFrames);
    pState->history.copyLast(voice.buffer.data(), n);
    voice.frames = n;
    voice.pos = 0;
    voice.gain = kEchoFeedback;
    voice.level = 0;
    voice.levelTarget = 1;
    voice.running = true;
    pState->echoCurrent = next;
    Q_UNUSED(sampleRate);
}

void PadFxHostEffect::processState(PadFxHostState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const GroupFeatureState& groupFeatures) {
    const int frames = engineParameters.framesPerBuffer();
    const double sampleRate = engineParameters.sampleRate();
    const int command = static_cast<int>(std::lround(pState->pRelease->get()));

    if (command != pState->lastCommand) {
        const double beatIndex = pState->pBeat ? pState->pBeat->get() : beatfx::kDefaultBeatIndex;
        const double lengthFrames = std::max(1.0,
                beatfx::beatFraction(beatIndex) * beatfx::beatSeconds(groupFeatures) *
                        sampleRate);
        // What ran stops: the sound comes back, an echo rings out.
        pState->dryTarget = 1;
        pState->fadeTarget = 0;
        if (command == kCommandEcho) {
            startEcho(pState, lengthFrames, sampleRate);
            pState->dryTarget = 0;
        } else if (command == kCommandBrake || command == kCommandSpin) {
            // A new replace effect starts at once; one that was fading out
            // stops.
            pState->type = command;
            pState->fade = 0;
            pState->fadeTarget = 1;
            if (command == kCommandBrake) {
                if (pState->pBrakeBeat) {
                    pState->pBrakeBeat->setValue(beatIndex);
                }
                pState->brakeState.clear();
                pState->brakeFirst = true;
            } else {
                pState->spinTime = 0;
                pState->spinOffset = 0;
                pState->spinLength = std::min(lengthFrames,
                        static_cast<double>(pState->history.frames() - 2));
            }
        }
        pState->lastCommand = command;
    }

    const bool idle = pState->type == 0 && !pState->echo[0].running &&
            !pState->echo[1].running && pState->dryGain == 1 && pState->dryTarget == 1;
    if (idle) {
        SampleUtil::copy(pOutput, pInput, engineParameters.samplesPerBuffer());
        pState->history.write(pInput, frames);
        return;
    }

    if (pState->type == kCommandBrake) {
        pState->brake.processChannel(&pState->brakeState,
                pInput,
                pState->brakeOut.data(),
                engineParameters,
                pState->brakeFirst ? EffectEnableState::Enabling : EffectEnableState::Enabled,
                groupFeatures);
        pState->brakeFirst = false;
    }

    const auto step = static_cast<CSAMPLE>(1.0 / (kFadeSeconds * sampleRate));
    const double seam = std::max(1.0, kEchoSeamSeconds * sampleRate);
    for (int f = 0; f < frames; ++f) {
        const CSAMPLE x0 = pInput[f * 2];
        const CSAMPLE x1 = pInput[f * 2 + 1];
        CSAMPLE y0 = x0;
        CSAMPLE y1 = x1;

        if (pState->type != 0) {
            CSAMPLE fx0 = x0;
            CSAMPLE fx1 = x1;
            if (pState->type == kCommandBrake) {
                fx0 = pState->brakeOut[f * 2];
                fx1 = pState->brakeOut[f * 2 + 1];
            } else {
                const double t = pState->spinTime / pState->spinLength;
                if (t < 1.0) {
                    const double speed = kSpinStartSpeed * (1.0 - t) * (1.0 - t);
                    pState->spinOffset += speed;
                    pState->history.read(pState->spinOffset, &fx0, &fx1);
                    const auto level = static_cast<CSAMPLE>(
                            std::min(1.0, (1.0 - t) / kSpinFadeShare));
                    fx0 *= level;
                    fx1 *= level;
                } else {
                    fx0 = 0;
                    fx1 = 0;
                }
                pState->spinTime += 1.0;
            }
            pState->fade = moveTowards(pState->fade, pState->fadeTarget, step);
            y0 = x0 + pState->fade * (fx0 - x0);
            y1 = x1 + pState->fade * (fx1 - x1);
        }

        pState->dryGain = moveTowards(pState->dryGain, pState->dryTarget, step);
        y0 *= pState->dryGain;
        y1 *= pState->dryGain;

        for (auto& voice : pState->echo) {
            if (!voice.running) {
                continue;
            }
            voice.level = moveTowards(voice.level, voice.levelTarget, step);
            const int pos = voice.pos;
            const auto window = static_cast<CSAMPLE>(
                    std::min({1.0, (pos + 1) / seam, (voice.frames - pos) / seam}));
            const CSAMPLE g = voice.gain * window * voice.level;
            y0 += voice.buffer[pos * 2] * g;
            y1 += voice.buffer[pos * 2 + 1] * g;
            if (++voice.pos >= voice.frames) {
                voice.pos = 0;
                voice.gain *= kEchoFeedback;
            }
            if (voice.gain < kSilent || (voice.level == 0 && voice.levelTarget == 0)) {
                voice.running = false;
            }
        }
        pOutput[f * 2] = y0;
        pOutput[f * 2 + 1] = y1;
    }

    if (pState->type != 0 && pState->fadeTarget == 0 && pState->fade == 0) {
        pState->type = 0;
    }
    // The recording stops while a replace effect plays, so BACKSPIN reads
    // what was heard before the push.
    if (pState->type == 0) {
        pState->history.write(pInput, frames);
    }
}
// End of AI-generated text.

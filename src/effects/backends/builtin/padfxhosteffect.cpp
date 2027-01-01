// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/backends/builtin/padfxhosteffect.h"

#include <algorithm>
#include <cmath>

#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/backends/builtin/beatfxdelayeffect.h"
#include "effects/backends/builtin/beatfxechoeffect.h"
#include "effects/backends/builtin/beatfxflangereffect.h"
#include "effects/backends/builtin/beatfxreverbeffect.h"
#include "effects/backends/builtin/beatfxrolleffect.h"
#include "effects/backends/builtin/beatfxspiraleffect.h"
#include "effects/backends/builtin/beatfxtranseffect.h"
#include "effects/backends/builtin/colorfxfiltereffect.h"
#include "engine/effects/engineeffectparameter.h"
#include "engine/engine.h"
#include "util/defs.h"
#include "util/sample.h"

namespace {
// Choice: the delay memory of the PAD FX ECHO, PING PONG and SPIRAL is sized
// for this rate (their 8 s hold 96000 frames: 2 s at 48 kHz, 1 s at 96 kHz).
// ROLL and SLIP ROLL hold 8 beats at 80 BPM at 48 kHz (6 s), a default
// preset: their 8 s are sized for kPadRollSizingRate (288800 frames: 6 s at
// 48 kHz, 3 s at 96 kHz). All types of both banks fit in 32 MB per deck. A
// longer beat is halved until it fits, so it stays on the beat.
constexpr int kPadDelaySizingRate = 12000;
constexpr int kPadRollSizingRate = 36100;
constexpr double kPadDelaySeconds = 8.0;
static_assert(kPadDelaySeconds == BeatFxRollState::kMaxSeconds);
// Room for the seam and the read point of the effects.
constexpr int kPadDelayMarginFrames = 512;
// Choice: a wet PAD FX rings at most 16 beats after its release.
constexpr double kPadTailBeats = 16.0;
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
        pMask = std::make_unique<PollingControlProxy>(
                ConfigKey(group, QStringLiteral("held_mask")),
                ControlFlag::AllowMissingOrInvalid);
        pBeatOffset = std::make_unique<PollingControlProxy>(
                ConfigKey(group, QStringLiteral("beat_offset")),
                ControlFlag::AllowMissingOrInvalid);
        padOut = mixxx::SampleBuffer(kMaxEngineSamples);
        padFx = mixxx::SampleBuffer(kMaxEngineSamples);
        padSend = mixxx::SampleBuffer(kMaxEngineSamples);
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
            static_cast<std::size_t>(brakeState.buffer.size()) +
            static_cast<std::size_t>(padOut.size()) + static_cast<std::size_t>(padFx.size()) +
            static_cast<std::size_t>(padSend.size());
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
    for (int p = 0; p < padfx::kNumPresets; ++p) {
        const QString items[3] = {QStringLiteral("type"),
                QStringLiteral("beat"),
                QStringLiteral("level")};
        for (int i = 0; i < 3; ++i) {
            m_table[p][i] = std::make_unique<PollingControlProxy>(
                    ConfigKey(QStringLiteral("[PadFX]"), padfx::tableItem(p, items[i])),
                    ControlFlag::AllowMissingOrInvalid);
        }
    }
    createInner(activeInputChannels, registeredOutputChannels);
}

namespace {
std::unique_ptr<EffectProcessor> makeInner(int type, EffectManifestPointer* pManifest) {
    switch (type) {
    case padfx::kRoll:
        *pManifest = BeatFxRoll::getManifest();
        return std::make_unique<BeatFxRoll>();
    case padfx::kSlipRoll:
        *pManifest = BeatFxSlipRoll::getManifest();
        return std::make_unique<BeatFxSlipRoll>();
    case padfx::kEcho:
        *pManifest = BeatFxEcho::getManifest();
        return std::make_unique<BeatFxEcho>();
    case padfx::kPingPong:
        *pManifest = BeatFxPingPongEffect::getManifest();
        return std::make_unique<BeatFxPingPongEffect>();
    case padfx::kSpiral:
        *pManifest = BeatFxSpiralEffect::getManifest();
        return std::make_unique<BeatFxSpiralEffect>();
    case padfx::kReverb:
        *pManifest = BeatFxReverbEffect::getManifest();
        return std::make_unique<BeatFxReverbEffect>();
    case padfx::kTrans:
        *pManifest = BeatFxTransEffect::getManifest();
        return std::make_unique<BeatFxTransEffect>();
    case padfx::kFlanger:
        *pManifest = BeatFxFlanger::getManifest();
        return std::make_unique<BeatFxFlanger>();
    case padfx::kPhaser:
        *pManifest = BeatFxPhaser::getManifest();
        return std::make_unique<BeatFxPhaser>();
    case padfx::kHpf:
    case padfx::kLpf:
        *pManifest = ColorFxFilter::getManifest();
        return std::make_unique<ColorFxFilter>();
    case padfx::kNoise:
        *pManifest = ColorFxNoise::getManifest();
        return std::make_unique<ColorFxNoise>();
    default:
        return nullptr;
    }
}

bool hasLongDelay(int type) {
    return type == padfx::kRoll || type == padfx::kSlipRoll || type == padfx::kEcho ||
            type == padfx::kPingPong || type == padfx::kSpiral;
}

/// The rate that a long-delay type's memory is sized for.
int delaySizingRate(int type) {
    return type == padfx::kRoll || type == padfx::kSlipRoll ? kPadRollSizingRate
                                                            : kPadDelaySizingRate;
}
} // namespace

void PadFxHostEffect::createInner(const QSet<ChannelHandleAndGroup>& activeInputChannels,
        const QSet<ChannelHandleAndGroup>& registeredOutputChannels) {
    for (int type = padfx::kFirstEffectType; type <= padfx::kLastEffectType; ++type) {
        const mixxx::EngineParameters delaySizing(
                mixxx::audio::SampleRate(delaySizingRate(type)), kMaxEngineFrames);
        Inner& inner = m_inner[type];
        EffectManifestPointer pManifest;
        inner.pEffect = makeInner(type, &pManifest);
        if (!inner.pEffect || !pManifest) {
            continue;
        }
        for (const auto& pParameter : pManifest->parameters()) {
            inner.parameters.insert(pParameter->id(),
                    EngineEffectParameterPointer(new EngineEffectParameter(pParameter)));
            if (pParameter->id() == QStringLiteral("beat")) {
                inner.beatMax = pParameter->getMaximum();
            }
        }
        inner.pBeat = inner.parameters.value(QStringLiteral("beat"));
        inner.pLevel = inner.parameters.value(QStringLiteral("depth"));
        inner.pColor = inner.parameters.value(QStringLiteral("color"));
        inner.wet = pManifest->addDryToWet();
        inner.pEffect->loadEngineEffectParameters(inner.parameters);
        inner.pEffect->initialize(activeInputChannels,
                registeredOutputChannels,
                hasLongDelay(type) ? delaySizing : maxParameters());
    }
}

const CSAMPLE* PadFxHostEffect::padStage(PadFxHostState* pState,
        const ChannelHandle& inputHandle,
        const ChannelHandle& outputHandle,
        const CSAMPLE* pInput,
        const mixxx::EngineParameters& engineParameters,
        const GroupFeatureState& groupFeatures) {
    if (!pState->pMask) {
        return pInput;
    }
    const auto maskBits = static_cast<unsigned long long>(std::llround(pState->pMask->get()));
    const int offset = static_cast<int>(std::lround(pState->pBeatOffset->get()));
    std::array<int, padfx::kNumTypes> activePreset;
    activePreset.fill(-1);
    bool work = false;
    for (int p = 0; p < padfx::kNumPresets; ++p) {
        if ((maskBits >> p) & 1ULL) {
            if (!((pState->prevMask >> p) & 1ULL)) {
                for (int i = 0; i < 3; ++i) {
                    pState->latched[p][i] = m_table[p][i]->get();
                }
            }
            const int type = static_cast<int>(std::lround(pState->latched[p][0]));
            if (padfx::isEffectType(type)) {
                activePreset[type] = p;
                work = true;
            }
        }
    }
    pState->prevMask = maskBits;
    for (const auto& voice : pState->voices) {
        work = work || voice.running;
    }
    if (!work) {
        return pInput;
    }

    const int frames = engineParameters.framesPerBuffer();
    const int samples = engineParameters.samplesPerBuffer();
    const double sampleRate = engineParameters.sampleRate();
    const auto step = static_cast<CSAMPLE>(frames / (kFadeSeconds * sampleRate));
    const double tailLimit =
            kPadTailBeats * beatfx::beatSeconds(groupFeatures) * sampleRate;
    CSAMPLE* y = pState->padOut.data();
    CSAMPLE* fx = pState->padFx.data();
    CSAMPLE* send = pState->padSend.data();
    SampleUtil::copy(y, pInput, samples);

    for (int type = padfx::kFirstEffectType; type <= padfx::kLastEffectType; ++type) {
        Inner& inner = m_inner[type];
        PadFxHostState::Voice& voice = pState->voices[type];
        const bool on = activePreset[type] >= 0;
        if (!inner.pEffect || (!on && !voice.running)) {
            continue;
        }
        if (on && activePreset[type] != voice.preset) {
            voice.preset = activePreset[type];
            voice.beatHalvings = 0;
        }
        if (on && !voice.running) {
            voice.running = true;
            voice.first = true;
            voice.gain = 0;
            voice.quietBuffers = 0;
        }
        if (on) {
            const int p = activePreset[type];
            voice.tailFrames = 0;
            if (inner.pBeat) {
                const double beat = std::clamp(
                        std::round(pState->latched[p][1]) + offset, 0.0, inner.beatMax);
                if (offset != voice.beatOffset) {
                    voice.beatOffset = offset;
                    voice.beatHalvings = 0;
                }
                if (hasLongDelay(type)) {
                    // Each step down is half the length. The halvings only
                    // go up while the pad is held, so a tempo change does
                    // not switch the length to and fro.
                    const double maxFrames =
                            kPadDelaySeconds * delaySizingRate(type) - kPadDelayMarginFrames;
                    while (beat - voice.beatHalvings > 0 &&
                            beatfx::beatFraction(beat - voice.beatHalvings) *
                                            beatfx::beatSeconds(groupFeatures) * sampleRate >
                                    maxFrames) {
                        ++voice.beatHalvings;
                    }
                }
                inner.pBeat->setValue(std::max(0.0, beat - voice.beatHalvings));
            }
            const double level = std::clamp(pState->latched[p][2], 0.0, 1.0);
            if (inner.pLevel) {
                inner.pLevel->setValue(level);
            }
            if (inner.pColor) {
                inner.pColor->setValue(type == padfx::kLpf ? 0.5 - 0.5 * level : 0.5 + 0.5 * level);
            }
        }
        const CSAMPLE g0 = voice.gain;
        const CSAMPLE g1 = moveTowards(g0, on ? 1.0f : 0.0f, step);
        const EffectEnableState enableState =
                voice.first ? EffectEnableState::Enabling : EffectEnableState::Enabled;
        voice.first = false;
        if (!inner.wet) {
            // The effect replaces the sound: crossfade to it.
            inner.pEffect->process(inputHandle,
                    outputHandle,
                    y,
                    fx,
                    engineParameters,
                    enableState,
                    groupFeatures);
            for (int f = 0; f < frames; ++f) {
                const CSAMPLE g = g0 + (g1 - g0) * (f + 1) / frames;
                y[f * 2] += g * (fx[f * 2] - y[f * 2]);
                y[f * 2 + 1] += g * (fx[f * 2 + 1] - y[f * 2 + 1]);
            }
            voice.gain = g1;
            if (!on && g1 == 0) {
                // Once more, switching off, so it starts clean next time.
                inner.pEffect->process(inputHandle,
                        outputHandle,
                        y,
                        fx,
                        engineParameters,
                        EffectEnableState::Disabling,
                        groupFeatures);
                voice.running = false;
            }
        } else {
            // The effect adds to the sound: fade its input, keep the tail.
            for (int f = 0; f < frames; ++f) {
                const CSAMPLE g = g0 + (g1 - g0) * (f + 1) / frames;
                send[f * 2] = y[f * 2] * g;
                send[f * 2 + 1] = y[f * 2 + 1] * g;
            }
            inner.pEffect->process(inputHandle,
                    outputHandle,
                    send,
                    fx,
                    engineParameters,
                    enableState,
                    groupFeatures);
            CSAMPLE peak = 0;
            for (int i = 0; i < samples; ++i) {
                y[i] += fx[i];
                peak = std::max(peak, std::abs(fx[i]));
            }
            voice.gain = g1;
            if (!on) {
                voice.tailFrames += frames;
                voice.quietBuffers = peak < kSilent ? voice.quietBuffers + 1 : 0;
                if (g1 == 0 && (voice.quietBuffers >= 2 || voice.tailFrames > tailLimit)) {
                    SampleUtil::clear(send, samples);
                    inner.pEffect->process(inputHandle,
                            outputHandle,
                            send,
                            fx,
                            engineParameters,
                            EffectEnableState::Disabling,
                            groupFeatures);
                    voice.running = false;
                }
            }
        }
    }
    return y;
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
    // The PAD FX first, then the Release FX on their sound.
    const CSAMPLE* pSound = padStage(
            pState, inputHandle, outputHandle, pInput, engineParameters, groupFeatures);
    processState(pState, pSound, pOutput, engineParameters, groupFeatures);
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
    // A length that does not fit is halved, so the repeats stay on the beat.
    while (lengthFrames > maxFrames) {
        lengthFrames *= 0.5;
    }
    const int n = std::max(static_cast<int>(lengthFrames), 1);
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

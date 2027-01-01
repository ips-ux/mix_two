#include "effects/backends/builtin/beatfxpitcheffect.h"

#include <rubberband/RubberBandStretcher.h>

#include <QCoreApplication>
#include <QPointer>
#include <QTimer>
#include <algorithm>
#include <mutex>
#include <vector>

#include "engine/effects/engineeffectparameter.h"
#include "util/math.h"
#include "util/sample.h"

namespace {
// The nine BEAT steps, as percent of the original pitch (manual: -50 to
// +100 %; 1 beat = the centre = no change).
constexpr std::array<double, 9> kPercent = {-50, -37.5, -25, -12.5, 0, 25, 50, 75, 100};
// AI-generated (Claude Code). Start of AI-generated text.
// The crossfade between the original sound and the shifted sound.
constexpr double kFadeSeconds = 0.010;
// The time of output that is thrown away at ON after an OFF, on top of the
// start delay (see processChannel).
constexpr double kDrainSeconds = 0.200;
// How often the main thread resets the stretchers that the audio thread
// handed over.
constexpr int kResetIntervalMs = 50;

// The PITCH states that exist, for the reset on the main thread. Only
// threads that are not the audio thread use it: states are made and deleted
// on the main thread, and the timer runs there. The audio thread only sets
// and reads the atomic `used` flags, so it never waits for this lock.
class StretcherResetRegistry {
  public:
    static StretcherResetRegistry& instance() {
        static StretcherResetRegistry registry;
        return registry;
    }
    void add(BeatFxPitchState* pState) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_states.push_back(pState);
        startTimer();
    }
    void remove(BeatFxPitchState* pState) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_states.erase(std::remove(m_states.begin(), m_states.end(), pState), m_states.end());
    }
    int resetAll() {
        std::lock_guard<std::mutex> lock(m_mutex);
        int count = 0;
        for (BeatFxPitchState* pState : m_states) {
            count += pState->resetUsedStretchers();
        }
        return count;
    }

  private:
    // One timer for all states, on the thread of the application (the main
    // thread), with the application as parent, so it ends with it. No new
    // thread. Without an application (some tests) there is no timer.
    void startTimer() {
        QCoreApplication* pApp = QCoreApplication::instance();
        if (m_pTimer || !pApp) {
            return;
        }
        auto* pTimer = new QTimer();
        pTimer->moveToThread(pApp->thread());
        QObject::connect(pTimer, &QTimer::timeout, pTimer, [] {
            StretcherResetRegistry::instance().resetAll();
        });
        QMetaObject::invokeMethod(
                pTimer,
                [pTimer, pApp] {
                    pTimer->setParent(pApp);
                    pTimer->start(kResetIntervalMs);
                },
                Qt::QueuedConnection);
        m_pTimer = pTimer;
    }

    std::mutex m_mutex;
    std::vector<BeatFxPitchState*> m_states;
    QPointer<QTimer> m_pTimer;
};
// End of AI-generated text.
} // namespace

BeatFxPitchState::BeatFxPitchState(const mixxx::EngineParameters& engineParameters)
        : EffectState(engineParameters) {
    planar[0] = mixxx::SampleBuffer(engineParameters.framesPerBuffer());
    planar[1] = mixxx::SampleBuffer(engineParameters.framesPerBuffer());
    audioParametersChanged(engineParameters);
    // AI-generated (Claude Code). Start of AI-generated text.
    StretcherResetRegistry::instance().add(this);
    // End of AI-generated text.
}

// AI-generated (Claude Code). Start of AI-generated text.
// After remove() the timer does not reach this state, and a reset that
// runs waits for the lock, so the stretchers are not in use when they go.
BeatFxPitchState::~BeatFxPitchState() {
    StretcherResetRegistry::instance().remove(this);
}

int BeatFxPitchState::resetUsedStretchers() {
    int count = 0;
    for (int i = 0; i < 2; ++i) {
        if (used[i].load(std::memory_order_acquire)) {
            pStretchers[i]->reset();
            used[i].store(false, std::memory_order_release);
            ++count;
        }
    }
    return count;
}

// static
int BeatFxPitchState::resetUsedStretchersNow() {
    return StretcherResetRegistry::instance().resetAll();
}
// End of AI-generated text.

void BeatFxPitchState::audioParametersChanged(const mixxx::EngineParameters& engineParameters) {
    // AI-generated (Claude Code). Start of AI-generated text.
    for (int i = 0; i < 2; ++i) {
        pStretchers[i] = std::make_unique<RubberBand::RubberBandStretcher>(
                engineParameters.sampleRate(),
                engineParameters.channelCount(),
                RubberBand::RubberBandStretcher::OptionProcessRealTime);
        pStretchers[i]->setMaxProcessSize(engineParameters.framesPerBuffer());
        pStretchers[i]->setTimeRatio(1.0);
        used[i].store(false, std::memory_order_release);
    }
    active = 0;
    // End of AI-generated text.
}

// static
QString BeatFxPitchEffect::getId() {
    return QStringLiteral("org.mixtwo.beatfx.pitch");
}

// static
EffectManifestPointer BeatFxPitchEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    beatfx::setCommonManifest(pManifest,
            getId(),
            QStringLiteral("PITCH"),
            QObject::tr("The effect changes the pitch of the sound, from -50 to +100 %."));
    pManifest->setAddDryToWet(false);
    beatfx::addBeatParameter(pManifest);
    beatfx::addDepthParameter(pManifest,
            QObject::tr("How far the pitch moves to the BEAT setting; all "
                        "the way counterclockwise is the original pitch"));
    return pManifest;
}

void BeatFxPitchEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pBeat = parameters.value("beat");
    m_pDepth = parameters.value("depth");
}

void BeatFxPitchEffect::processChannel(BeatFxPitchState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(groupFeatures);
    int index = static_cast<int>(std::lround(m_pBeat->value()));
    index = math_clamp(index, 0, static_cast<int>(kPercent.size()) - 1);
    const double ratio = 1.0 + kPercent[index] / 100.0 * m_pDepth->value();
    // AI-generated (Claude Code). Start of AI-generated text.
    // ON with a stale stretcher (the spare was not clean at OFF): if the
    // spare is clean now, play it and hand the stale one over; else drain.
    if (enableState == EffectEnableState::Enabling && pState->stale) {
        const int spare = 1 - pState->active;
        if (!pState->used[spare].load(std::memory_order_acquire)) {
            pState->used[pState->active].store(true, std::memory_order_release);
            pState->active = spare;
            pState->stale = false;
            // A drain that OFF stopped was for the other stretcher.
            pState->discardFrames = 0;
        }
    }
    // End of AI-generated text.
    RubberBand::RubberBandStretcher* pStretcher = pState->stretcher();
    pStretcher->setPitchScale(ratio);

    const SINT frames = engineParameters.framesPerBuffer();
    // AI-generated (Claude Code). Start of AI-generated text.
    // At ON after an OFF with no clean spare: the output that is still
    // queued, the input inside the stretcher (its start delay) and the tail
    // of its analysis windows are old sound. The tail length is not
    // documented; in the test the old sound still came up to 93 ms after ON
    // at 48 kHz when only the start delay was thrown away. 100 ms on top was
    // enough at 44.1, 48 and 96 kHz; 200 ms are thrown away on top, plus one
    // buffer, for a margin.
    if (enableState == EffectEnableState::Enabling && pState->stale) {
        pState->discardFrames = static_cast<SINT>(pStretcher->available()) +
                static_cast<SINT>(pStretcher->getStartDelay()) +
                static_cast<SINT>(kDrainSeconds * engineParameters.sampleRate()) + frames;
        pState->stale = false;
    }
    // End of AI-generated text.
    SampleUtil::deinterleaveBuffer(pState->planar[0].data(), pState->planar[1].data(), pInput, frames);
    CSAMPLE* planar[2]{pState->planar[0].data(), pState->planar[1].data()};
    pStretcher->process(planar, frames, false);
    const SINT toRead = math_min(static_cast<SINT>(pStretcher->available()), frames);
    const SINT received = pStretcher->retrieve(planar, toRead);
    SampleUtil::interleaveBuffer(pOutput, pState->planar[0].data(), pState->planar[1].data(), received);
    if (received < frames) {
        SampleUtil::clear(pOutput + received * 2, (frames - received) * 2);
    }
    // AI-generated (Claude Code). Start of AI-generated text.
    // A buffer that holds any old sound is not used.
    const bool fresh = pState->discardFrames <= 0;
    pState->discardFrames = std::max<SINT>(0, pState->discardFrames - received);
    // End of AI-generated text.

    // AI-generated (Claude Code). Start of AI-generated text.
    // Rubber Band needs some input before it gives output. Until a whole
    // buffer of shifted sound is there, the original sound plays, then a
    // 10 ms crossfade goes to the shifted sound, so there is no silent gap
    // at on. At LEVEL/DEPTH 0 (no shift) it fades back to the original sound,
    // which has no extra delay.
    const bool ready = received == frames && fresh;
    const bool shifted = std::abs(ratio - 1.0) > 1e-4;
    const double fadeStep = 1.0 / (kFadeSeconds * engineParameters.sampleRate());
    double wet = pState->wetShare;
    for (SINT f = 0; f < frames; ++f) {
        const double target = ready && shifted ? 1.0 : 0.0;
        wet += std::clamp(target - wet, -fadeStep, fadeStep);
        const auto w = static_cast<CSAMPLE>(wet);
        pOutput[f * 2] = pInput[f * 2] * (1 - w) + pOutput[f * 2] * w;
        pOutput[f * 2 + 1] = pInput[f * 2 + 1] * (1 - w) + pOutput[f * 2 + 1] * w;
    }
    pState->wetShare = enableState == EffectEnableState::Disabling ? 0.0 : wet;
    // End of AI-generated text.

    // AI-generated (Claude Code). Start of AI-generated text.
    // Fade between the original sound and the shifted sound at on and off,
    // so neither edge clicks.
    beatfx::fadeWetToDry(pInput, pOutput, static_cast<int>(frames), enableState);
    // End of AI-generated text.
    // AI-generated (Claude Code). Start of AI-generated text.
    if (enableState == EffectEnableState::Disabling) {
        // No reset() here. Swap to the spare if the main thread has reset
        // it, and hand the used stretcher over; else drain at the next ON.
        const int spare = 1 - pState->active;
        if (!pState->used[spare].load(std::memory_order_acquire)) {
            pState->used[pState->active].store(true, std::memory_order_release);
            pState->active = spare;
            pState->stale = false;
            pState->discardFrames = 0;
        } else {
            pState->stale = true;
        }
    }
    // End of AI-generated text.
}

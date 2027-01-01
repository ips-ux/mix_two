// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/backends/builtin/colorfxmoreeffects.h"

#include <Reverb.h>

#include <algorithm>
#include <cmath>

#include "engine/effects/engineeffectparameter.h"
#include "util/math.h"
#include "util/rampingvalue.h"
#include "util/sample.h"

namespace {
// Choice: each effect comes in over the first 5 % of the turn.
constexpr double kFadeSpan = 0.05;
// Below this level (-100 dBFS) a tail counts as silent.
constexpr CSAMPLE kSilent = 1e-5f;

bool atCentre(double color) {
    return std::abs(color - 0.5) * 2.0 <= colorfx::kDeadZone;
}

// True when the knob rests in the centre and nothing is left to hear.
bool bypass(double target, const colorfx::Knob& knob, CSAMPLE prevWet) {
    return atCentre(target) && (knob.atCentre() || !knob.started()) && prevWet == 0;
}

// Runs `perFrame(turn, left, right)` for each frame in blocks of
// colorfx::kBlockFrames with a smoothed knob, and mixes its result into the
// dry sound by the wet share of the turn.
template<typename PerBlock, typename PerFrame>
void runBlocks(colorfx::Knob* pKnob,
        CSAMPLE* pPrevWet,
        double target,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        PerBlock perBlock,
        PerFrame perFrame) {
    const int frames = engineParameters.framesPerBuffer();
    const double sampleRate = engineParameters.sampleRate();
    for (int start = 0; start < frames; start += colorfx::kBlockFrames) {
        const int n = std::min(colorfx::kBlockFrames, frames - start);
        const colorfx::Turn t = colorfx::turn(pKnob->step(target, n, sampleRate));
        perBlock(t);
        const auto wet = static_cast<CSAMPLE>(colorfx::wetWeight(t.amount, kFadeSpan));
        const CSAMPLE w0 = *pPrevWet;
        const CSAMPLE dw = (wet - w0) / n;
        for (int f = start; f < start + n; ++f) {
            const CSAMPLE x0 = pInput[f * 2];
            const CSAMPLE x1 = pInput[f * 2 + 1];
            CSAMPLE l = x0;
            CSAMPLE r = x1;
            perFrame(t, &l, &r);
            const CSAMPLE w = w0 + dw * (f - start + 1);
            pOutput[f * 2] = x0 + w * (l - x0);
            pOutput[f * 2 + 1] = x1 + w * (r - x1);
        }
        *pPrevWet = wet;
    }
}

EffectManifestPointer makeManifest(const QString& id,
        const QString& name,
        const QString& description,
        const QString& colorDescription) {
    EffectManifestPointer pManifest(new EffectManifest());
    colorfx::setCommonManifest(pManifest, id, name, description, colorDescription);
    return pManifest;
}
} // namespace

// ---- SPACE ----

ColorFxSpaceState::ColorFxSpaceState(const mixxx::EngineParameters& engineParameters)
        : EffectState(engineParameters),
          sampleRate(static_cast<float>(engineParameters.sampleRate())),
          pReverb(std::make_unique<MixxxPlateX2>()),
          send(kMaxEngineSamples),
          wet(kMaxEngineSamples) {
    pReverb->init(sampleRate);
    clear();
}

ColorFxSpaceState::~ColorFxSpaceState() = default;

namespace {
// Choice: the band edges of the reverb send and the plate's settings.
constexpr double kSpaceLowPassHz = 2500.0;
constexpr double kSpaceHighPassHz = 300.0;
constexpr float kSpaceBandwidth = 0.9f;
constexpr float kSpaceDamping = 0.5f;
constexpr float kSpaceMinDecay = 0.5f;
constexpr float kSpaceMaxDecay = 0.85f;
} // namespace

QString ColorFxSpaceEffect::getId() {
    return QStringLiteral("org.mixtwo.colorfx.space");
}

EffectManifestPointer ColorFxSpaceEffect::getManifest() {
    return makeManifest(getId(),
            QStringLiteral("SPACE"),
            QObject::tr("A reverb on part of the sound."),
            QObject::tr("Left: reverb on the mid and low range. "
                        "Right: reverb on the mid and high range."));
}

void ColorFxSpaceEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pColor = parameters.value("color");
}

void ColorFxSpaceEffect::processChannel(ColorFxSpaceState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(groupFeatures);
    const double target = m_pColor->value();
    const int frames = engineParameters.framesPerBuffer();
    const int samples = engineParameters.samplesPerBuffer();
    const double sampleRate = engineParameters.sampleRate();
    if (atCentre(target) && (pState->knob.atCentre() || !pState->knob.started()) &&
            pState->tailSilent && pState->prevLow == 0 && pState->prevHigh == 0) {
        SampleUtil::copy(pOutput, pInput, samples);
        pState->running = false;
    } else {
        if (pState->sampleRate != static_cast<float>(sampleRate)) {
            // MixxxPlateX2::setSamplerate() does not allocate: it stores the
            // rate and calls activate(), which clears the delay lines
            // (memset) and sets the LFOs. The lines keep the lengths of the
            // rate at init().
            pState->sampleRate = static_cast<float>(sampleRate);
            pState->pReverb->setSamplerate(pState->sampleRate);
        }
        if (!pState->running) {
            pState->pReverb->activate();
            pState->running = true;
        }
        CSAMPLE* pSend = pState->send.data();
        CSAMPLE* pWet = pState->wet.data();
        double amount = 0;
        for (int start = 0; start < frames; start += colorfx::kBlockFrames) {
            const int n = std::min(colorfx::kBlockFrames, frames - start);
            const colorfx::Turn t = colorfx::turn(pState->knob.step(target, n, sampleRate));
            amount = t.amount <= colorfx::kDeadZone ? 0.0 : t.amount;
            pState->low.set(colorfx::Biquad::Type::LowPass, kSpaceLowPassHz, 0.7, sampleRate);
            pState->high.set(colorfx::Biquad::Type::HighPass, kSpaceHighPassHz, 0.7, sampleRate);
            const auto lowTarget = static_cast<CSAMPLE_GAIN>(t.right ? 0.0 : amount);
            const auto highTarget = static_cast<CSAMPLE_GAIN>(t.right ? amount : 0.0);
            const RampingValue<CSAMPLE_GAIN> low(pState->prevLow, lowTarget, n);
            const RampingValue<CSAMPLE_GAIN> high(pState->prevHigh, highTarget, n);
            for (int f = start; f < start + n; ++f) {
                CSAMPLE lowL = pInput[f * 2] * low.getNth(f - start);
                CSAMPLE lowR = pInput[f * 2 + 1] * low.getNth(f - start);
                pState->low.run(&lowL, &lowR);
                CSAMPLE highL = pInput[f * 2] * high.getNth(f - start);
                CSAMPLE highR = pInput[f * 2 + 1] * high.getNth(f - start);
                pState->high.run(&highL, &highR);
                pSend[f * 2] = lowL + highL;
                pSend[f * 2 + 1] = lowR + highR;
            }
            pState->prevLow = lowTarget;
            pState->prevHigh = highTarget;
        }
        const float decay = kSpaceMinDecay +
                static_cast<float>(amount) * (kSpaceMaxDecay - kSpaceMinDecay);
        pState->pReverb->processBuffer(
                pSend, pWet, samples, kSpaceBandwidth, decay, kSpaceDamping, 1.0f, 1.0f);
        CSAMPLE peak = 0;
        for (int i = 0; i < samples; ++i) {
            pOutput[i] = pInput[i] + pWet[i];
            peak = std::max(peak, std::abs(pWet[i]));
        }
        pState->tailSilent = peak < kSilent;
    }
    if (enableState == EffectEnableState::Disabling) {
        pState->clear();
    }
}

// ---- CRUSH ----

namespace {
// Choice: left, the drive rises from 1 to 20; the level is kept for a
// sound at -10 dBFS. Right: 16 to 4 bits, the sample rate down to 1/8,
// then a high-pass filter from 30 Hz to 4 kHz.
constexpr double kCrushMaxDrive = 20.0;
constexpr double kCrushReference = 0.3;
constexpr double kCrushMinBits = 4.0;
constexpr int kCrushMaxHold = 8;
constexpr double kCrushLowHz = 30.0;
constexpr double kCrushHighHz = 4000.0;
} // namespace

QString ColorFxCrushEffect::getId() {
    return QStringLiteral("org.mixtwo.colorfx.crush");
}

EffectManifestPointer ColorFxCrushEffect::getManifest() {
    return makeManifest(getId(),
            QStringLiteral("CRUSH"),
            QObject::tr("Distorts or crushes the sound."),
            QObject::tr("Left: more distortion. Right: a crushed sound through a "
                        "high-pass filter that rises."));
}

void ColorFxCrushEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pColor = parameters.value("color");
}

void ColorFxCrushEffect::processChannel(ColorFxCrushState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(groupFeatures);
    const double target = m_pColor->value();
    if (bypass(target, pState->knob, pState->prevWet)) {
        SampleUtil::copy(pOutput, pInput, engineParameters.samplesPerBuffer());
    } else {
        const double sampleRate = engineParameters.sampleRate();
        CSAMPLE drive = 1;
        CSAMPLE makeup = 1;
        CSAMPLE levels = 32768;
        int hold = 1;
        runBlocks(
                &pState->knob,
                &pState->prevWet,
                target,
                pInput,
                pOutput,
                engineParameters,
                [&](const colorfx::Turn& t) {
                    if (t.right != pState->prevRight) {
                        pState->highPass.clear();
                        pState->holdCount = 0;
                        pState->prevRight = t.right;
                    }
                    if (t.right) {
                        levels = static_cast<CSAMPLE>(
                                std::pow(2.0, 15.0 - (15.0 - (kCrushMinBits - 1)) * t.amount));
                        hold = 1 + static_cast<int>(std::lround((kCrushMaxHold - 1) * t.amount));
                        pState->highPass.set(colorfx::Biquad::Type::HighPass,
                                colorfx::sweepHz(kCrushLowHz, kCrushHighHz, t.amount),
                                0.7,
                                sampleRate);
                    } else {
                        drive = static_cast<CSAMPLE>(1.0 + (kCrushMaxDrive - 1.0) * t.amount);
                        makeup = static_cast<CSAMPLE>(
                                kCrushReference / std::tanh(drive * kCrushReference));
                    }
                },
                [&](const colorfx::Turn& t, CSAMPLE* pLeft, CSAMPLE* pRight) {
                    if (t.right) {
                        if (pState->holdCount <= 0) {
                            pState->holdLeft = std::round(*pLeft * levels) / levels;
                            pState->holdRight = std::round(*pRight * levels) / levels;
                            pState->holdCount = hold;
                        }
                        --pState->holdCount;
                        *pLeft = pState->holdLeft;
                        *pRight = pState->holdRight;
                        pState->highPass.run(pLeft, pRight);
                    } else {
                        *pLeft = std::tanh(drive * *pLeft) * makeup;
                        *pRight = std::tanh(drive * *pRight) * makeup;
                    }
                });
    }
    if (enableState == EffectEnableState::Disabling) {
        pState->clear();
    }
}

// ---- PITCH ----

namespace {
// Choice: an octave down at the left end, an octave up at the right end.
constexpr double kPitchMaxSemitones = 12.0;
} // namespace

QString ColorFxPitchEffect::getId() {
    return QStringLiteral("org.mixtwo.colorfx.pitch");
}

EffectManifestPointer ColorFxPitchEffect::getManifest() {
    return makeManifest(getId(),
            QStringLiteral("PITCH"),
            QObject::tr("Changes the pitch of the sound."),
            QObject::tr("Left: the pitch descends. Right: the pitch rises."));
}

void ColorFxPitchEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pColor = parameters.value("color");
}

void ColorFxPitchEffect::processChannel(ColorFxPitchState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(groupFeatures);
    const double target = m_pColor->value();
    const int frames = engineParameters.framesPerBuffer();
    if (bypass(target, pState->knob, pState->prevWet)) {
        SampleUtil::copy(pOutput, pInput, engineParameters.samplesPerBuffer());
        // Keep recording, so the shifter has sound when the knob turns.
        for (int f = 0; f < frames; ++f) {
            pState->line.write(pInput[f * 2], pInput[f * 2 + 1]);
        }
    } else {
        // Two taps sweep through a window, each faded by a sine squared
        // window; their read position moves at the pitch ratio.
        const double window = ColorFxPitchState::kWindowSeconds * engineParameters.sampleRate();
        double ratio = 1;
        runBlocks(
                &pState->knob,
                &pState->prevWet,
                target,
                pInput,
                pOutput,
                engineParameters,
                [&](const colorfx::Turn& t) {
                    const double semitones = (t.right ? 1.0 : -1.0) * kPitchMaxSemitones * t.amount;
                    ratio = std::pow(2.0, semitones / 12.0);
                },
                [&](const colorfx::Turn&, CSAMPLE* pLeft, CSAMPLE* pRight) {
                    pState->line.write(*pLeft, *pRight);
                    double phase = pState->phase + (1.0 - ratio) / window;
                    phase -= std::floor(phase);
                    pState->phase = phase;
                    double phase2 = phase + 0.5;
                    phase2 -= std::floor(phase2);
                    CSAMPLE aL, aR, bL, bR;
                    pState->line.read(1.0 + phase * window, &aL, &aR);
                    pState->line.read(1.0 + phase2 * window, &bL, &bR);
                    const double s = std::sin(M_PI * phase);
                    const auto w1 = static_cast<CSAMPLE>(s * s);
                    *pLeft = aL * w1 + bL * (1 - w1);
                    *pRight = aR * w1 + bR * (1 - w1);
                });
    }
    if (enableState == EffectEnableState::Disabling) {
        pState->clear();
    }
}

// ---- JET ----

namespace {
// Choice: the flanger delay sweeps between 1 and 8 ms once in 4 beats;
// the feedback reaches 0.8 at the ends (negative on the left).
constexpr double kJetMinMs = 1.0;
constexpr double kJetMaxMs = 8.0;
constexpr double kJetBeats = 4.0;
constexpr double kJetMaxFeedback = 0.8;
} // namespace

QString ColorFxJetEffect::getId() {
    return QStringLiteral("org.mixtwo.colorfx.jet");
}

EffectManifestPointer ColorFxJetEffect::getManifest() {
    return makeManifest(getId(),
            QStringLiteral("JET"),
            QObject::tr("A jet-like flanger sound."),
            QObject::tr("Left: a hollow flanger. Right: a ringing flanger."));
}

void ColorFxJetEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pColor = parameters.value("color");
}

void ColorFxJetEffect::processChannel(ColorFxJetState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double target = m_pColor->value();
    const int frames = engineParameters.framesPerBuffer();
    const double sampleRate = engineParameters.sampleRate();
    if (bypass(target, pState->knob, pState->prevWet)) {
        SampleUtil::copy(pOutput, pInput, engineParameters.samplesPerBuffer());
        for (int f = 0; f < frames; ++f) {
            pState->line.write(pInput[f * 2], pInput[f * 2 + 1]);
        }
        pState->lastLeft = 0;
        pState->lastRight = 0;
    } else {
        const double lfoStep = 1.0 / (kJetBeats * beatfx::beatSeconds(groupFeatures) * sampleRate);
        CSAMPLE feedback = 0;
        runBlocks(
                &pState->knob,
                &pState->prevWet,
                target,
                pInput,
                pOutput,
                engineParameters,
                [&](const colorfx::Turn& t) {
                    feedback = static_cast<CSAMPLE>(
                            (t.right ? 1.0 : -1.0) * kJetMaxFeedback * t.amount);
                },
                [&](const colorfx::Turn&, CSAMPLE* pLeft, CSAMPLE* pRight) {
                    const double ms = kJetMinMs +
                            (kJetMaxMs - kJetMinMs) * (0.5 - 0.5 * std::cos(2.0 * M_PI * pState->lfo));
                    pState->lfo += lfoStep;
                    pState->lfo -= std::floor(pState->lfo);
                    pState->line.write(
                            colorfx::clampSample(*pLeft + feedback * pState->lastLeft),
                            colorfx::clampSample(*pRight + feedback * pState->lastRight));
                    CSAMPLE dL, dR;
                    pState->line.read(ms * 0.001 * sampleRate, &dL, &dR);
                    pState->lastLeft = dL;
                    pState->lastRight = dR;
                    *pLeft = 0.5f * (*pLeft + dL);
                    *pRight = 0.5f * (*pRight + dR);
                });
    }
    if (enableState == EffectEnableState::Disabling) {
        pState->clear();
    }
}

// ---- GATE COMP ----

namespace {
// Choice: the gate opens above a threshold that rises to 0.1 (-20 dBFS)
// at the left end. The compressor's threshold goes from -10 to -30 dBFS
// and its ratio from 1:1 to 8:1 to the right; half of the gain it takes
// at the threshold is given back (make-up).
constexpr CSAMPLE kGateMaxThreshold = 0.1f;
constexpr double kGateAttackSeconds = 0.001;
constexpr double kGateReleaseSeconds = 0.06;
constexpr double kCompAttackSeconds = 0.005;
constexpr double kCompReleaseSeconds = 0.1;
} // namespace

QString ColorFxGateCompEffect::getId() {
    return QStringLiteral("org.mixtwo.colorfx.gatecomp");
}

EffectManifestPointer ColorFxGateCompEffect::getManifest() {
    return makeManifest(getId(),
            QStringLiteral("GATE COMP"),
            QObject::tr("A gate or a compressor."),
            QObject::tr("Left: quiet parts are cut. Right: the sound is compressed "
                        "and made louder."));
}

void ColorFxGateCompEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pColor = parameters.value("color");
}

void ColorFxGateCompEffect::processChannel(ColorFxGateCompState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(groupFeatures);
    const double target = m_pColor->value();
    if (bypass(target, pState->knob, pState->prevWet)) {
        SampleUtil::copy(pOutput, pInput, engineParameters.samplesPerBuffer());
        pState->envelope = 0;
        pState->gain = 1;
    } else {
        const double sampleRate = engineParameters.sampleRate();
        const auto coefficient = [sampleRate](double seconds) {
            return static_cast<CSAMPLE>(1.0 - std::exp(-1.0 / (seconds * sampleRate)));
        };
        const CSAMPLE gateAttack = coefficient(kGateAttackSeconds);
        const CSAMPLE gateRelease = coefficient(kGateReleaseSeconds);
        const CSAMPLE compAttack = coefficient(kCompAttackSeconds);
        const CSAMPLE compRelease = coefficient(kCompReleaseSeconds);
        CSAMPLE threshold = 0;
        double thresholdDb = 0;
        double ratio = 1;
        double makeupDb = 0;
        runBlocks(
                &pState->knob,
                &pState->prevWet,
                target,
                pInput,
                pOutput,
                engineParameters,
                [&](const colorfx::Turn& t) {
                    if (t.right != pState->prevRight) {
                        pState->envelope = 0;
                        pState->gain = 1;
                        pState->prevRight = t.right;
                    }
                    threshold = kGateMaxThreshold * static_cast<CSAMPLE>(t.amount);
                    thresholdDb = -10.0 - 20.0 * t.amount;
                    ratio = 1.0 + 7.0 * t.amount;
                    makeupDb = -thresholdDb * (1.0 - 1.0 / ratio) * 0.5;
                },
                [&](const colorfx::Turn& t, CSAMPLE* pLeft, CSAMPLE* pRight) {
                    const CSAMPLE peak = std::max(std::abs(*pLeft), std::abs(*pRight));
                    CSAMPLE gainTarget = 1;
                    if (t.right) {
                        pState->envelope += (peak - pState->envelope) *
                                (peak > pState->envelope ? compAttack : compRelease);
                        const double levelDb =
                                20.0 * std::log10(std::max<double>(pState->envelope, 1e-9));
                        const double over = levelDb - thresholdDb;
                        const double gainDb = (over > 0 ? -over * (1.0 - 1.0 / ratio) : 0.0) +
                                makeupDb;
                        gainTarget = static_cast<CSAMPLE>(db2ratio(gainDb));
                        pState->gain += (gainTarget - pState->gain) * compAttack;
                    } else {
                        pState->envelope += (peak - pState->envelope) *
                                (peak > pState->envelope ? gateAttack : gateRelease);
                        if (threshold > 0 && pState->envelope < threshold) {
                            const CSAMPLE share = pState->envelope / threshold;
                            gainTarget = share * share;
                        }
                        pState->gain += (gainTarget - pState->gain) *
                                (gainTarget > pState->gain ? gateAttack : gateRelease);
                    }
                    *pLeft *= pState->gain;
                    *pRight *= pState->gain;
                });
    }
    if (enableState == EffectEnableState::Disabling) {
        pState->clear();
    }
}
// End of AI-generated text.

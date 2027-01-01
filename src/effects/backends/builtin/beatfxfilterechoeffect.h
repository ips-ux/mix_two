#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: BEAT FX that are an echo with an insert in the feedback path, so
// each repeat passes the insert once more: HPF ECHO, LPF ECHO, BPF ECHO,
// CRUSH ECHO, UP ECHO, DOWN ECHO, SPIRAL UP and SPIRAL DOWN. rekordbox has
// these names, but no manual describes them, so the sound is Mix Two's
// choice until it is compared with a rekordbox recording. BEAT sets the
// repeat time (1/16 to 16 beats) and LEVEL/DEPTH the balance, as ECHO.
//   HPF ECHO: high-pass 1 kHz, Q 0.71; repeats fade by 0.62.
//   LPF ECHO: low-pass 1.5 kHz, Q 0.71; repeats fade by 0.62.
//   BPF ECHO: band-pass 1 kHz, Q 1.4; repeats fade by 0.62.
//   CRUSH ECHO: 11.025 kHz sample hold, 8 bits; repeats fade by 0.62.
//   UP ECHO / DOWN ECHO: each repeat 2 semitones higher / lower; repeats
//     fade by 0.62.
//   SPIRAL UP / SPIRAL DOWN: each repeat 1 semitone higher / lower, with
//     the feedback of SPIRAL (0.35 to 0.92, rising with LEVEL/DEPTH).

#include "effects/backends/builtin/beatfxfeedbackecho.h"
#include "util/class.h"

namespace beatfx {

enum class EchoInsertKind {
    HighPass,
    LowPass,
    BandPass,
    Crush,
    PitchUp,
    PitchDown,
    SpiralUp,
    SpiralDown,
};

constexpr bool isPitchKind(EchoInsertKind kind) {
    return kind == EchoInsertKind::PitchUp || kind == EchoInsertKind::PitchDown ||
            kind == EchoInsertKind::SpiralUp || kind == EchoInsertKind::SpiralDown;
}

/// The pitch change of one repeat, in semitones (0 for the filter kinds).
constexpr double semitonesPerRepeat(EchoInsertKind kind) {
    switch (kind) {
    case EchoInsertKind::PitchUp:
        return 2.0;
    case EchoInsertKind::PitchDown:
        return -2.0;
    case EchoInsertKind::SpiralUp:
        return 1.0;
    case EchoInsertKind::SpiralDown:
        return -1.0;
    default:
        return 0.0;
    }
}

template<EchoInsertKind Kind>
struct EchoInsert {
    void resize(const mixxx::EngineParameters& engineParameters) {
        if (isPitchKind(Kind)) {
            shifter.resize(engineParameters);
        }
    }
    void clear() {
        svf.clear();
        crusher.clear();
        shifter.clear();
    }
    void prepare(double sampleRate, double delayFrames) {
        if (isPitchKind(Kind)) {
            shifter.setWindowForDelay(delayFrames, sampleRate);
        }
        switch (Kind) {
        case EchoInsertKind::HighPass:
            svf.set(1000.0, 0.71, sampleRate);
            break;
        case EchoInsertKind::LowPass:
            svf.set(1500.0, 0.71, sampleRate);
            break;
        case EchoInsertKind::BandPass:
            svf.set(1000.0, 1.4, sampleRate);
            break;
        default:
            break;
        }
    }
    /// The delay that the insert adds. The filters and the crusher add less
    /// than 0.5 ms per repeat near their corner and count as 0; the pitch
    /// shifter adds half its window.
    double latencyFrames(double sampleRate) const {
        return isPitchKind(Kind) ? shifter.latencyFrames(sampleRate) : 0.0;
    }
    void process(CSAMPLE* pLeft, CSAMPLE* pRight, double sampleRate) {
        switch (Kind) {
        case EchoInsertKind::HighPass:
            svf.process(Svf::Mode::HighPass, pLeft, pRight);
            break;
        case EchoInsertKind::LowPass:
            svf.process(Svf::Mode::LowPass, pLeft, pRight);
            break;
        case EchoInsertKind::BandPass:
            svf.process(Svf::Mode::BandPass, pLeft, pRight);
            break;
        case EchoInsertKind::Crush:
            crusher.process(11025.0, 8, sampleRate, pLeft, pRight);
            break;
        default:
            shifter.process(std::exp2(semitonesPerRepeat(Kind) / 12.0), sampleRate, pLeft, pRight);
            break;
        }
    }

    Svf svf;
    Crusher crusher;
    DopplerPitchShifter shifter;
};

} // namespace beatfx

template<beatfx::EchoInsertKind Kind>
class BeatFxFilterEchoState : public EffectState {
  public:
    explicit BeatFxFilterEchoState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        audioParametersChanged(engineParameters);
    }
    void audioParametersChanged(const mixxx::EngineParameters& engineParameters) {
        echo.resize(engineParameters);
        clear();
    }
    void clear() {
        echo.clear();
        prevDepth = 0;
    }

    beatfx::FeedbackEcho<beatfx::EchoInsert<Kind>> echo;
    CSAMPLE_GAIN prevDepth = 0;
};

template<beatfx::EchoInsertKind Kind>
class BeatFxFilterEchoEffect : public EffectProcessorImpl<BeatFxFilterEchoState<Kind>> {
  public:
    BeatFxFilterEchoEffect() = default;
    ~BeatFxFilterEchoEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(BeatFxFilterEchoState<Kind>* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    QString debugString() const {
        return getId();
    }

    EngineEffectParameterPointer m_pBeat;
    EngineEffectParameterPointer m_pDepth;

    DISALLOW_COPY_AND_ASSIGN(BeatFxFilterEchoEffect);
};

using BeatFxHpfEcho = BeatFxFilterEchoEffect<beatfx::EchoInsertKind::HighPass>;
using BeatFxLpfEcho = BeatFxFilterEchoEffect<beatfx::EchoInsertKind::LowPass>;
using BeatFxBpfEcho = BeatFxFilterEchoEffect<beatfx::EchoInsertKind::BandPass>;
using BeatFxCrushEcho = BeatFxFilterEchoEffect<beatfx::EchoInsertKind::Crush>;
using BeatFxUpEcho = BeatFxFilterEchoEffect<beatfx::EchoInsertKind::PitchUp>;
using BeatFxDownEcho = BeatFxFilterEchoEffect<beatfx::EchoInsertKind::PitchDown>;
using BeatFxSpiralUp = BeatFxFilterEchoEffect<beatfx::EchoInsertKind::SpiralUp>;
using BeatFxSpiralDown = BeatFxFilterEchoEffect<beatfx::EchoInsertKind::SpiralDown>;
// End of AI-generated text.

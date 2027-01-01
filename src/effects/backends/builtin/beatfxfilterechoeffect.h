#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: BEAT FX HPF ECHO, LPF ECHO, BPF ECHO and CRUSH ECHO. rekordbox
// has these names, but no manual describes them, so the sound is Mix Two's
// choice until it is compared with a rekordbox recording: an ECHO (BEAT
// 1/16 to 16 beats, repeats fade by 0.62, LEVEL/DEPTH is the balance) with
// a filter or a bit crusher in the feedback path, so each repeat is thinner
// or rougher than the one before.
//   HPF ECHO: high-pass 1 kHz, Q 0.71.
//   LPF ECHO: low-pass 1.5 kHz, Q 0.71.
//   BPF ECHO: band-pass 1 kHz, Q 1.4.
//   CRUSH ECHO: 11.025 kHz sample hold, 8 bits.

#include "effects/backends/builtin/beatfxfeedbackecho.h"
#include "util/class.h"

namespace beatfx {

enum class EchoInsertKind {
    HighPass,
    LowPass,
    BandPass,
    Crush,
};

template<EchoInsertKind Kind>
struct FilterInsert {
    void clear() {
        svf.clear();
        crusher.clear();
    }
    void prepare(double sampleRate) {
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
        case EchoInsertKind::Crush:
            break;
        }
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
        }
    }

    Svf svf;
    Crusher crusher;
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

    beatfx::FeedbackEcho<beatfx::FilterInsert<Kind>> echo;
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
// End of AI-generated text.

#pragma once

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the SOUND COLOR FX that the DDJ-800 buttons do not hold but
// rekordbox offers in its USER mode: SPACE, CRUSH, PITCH, JET and GATE COMP.
// Like the others, each has one COLOR knob; the centre is a true bypass,
// and the effect comes in gradually from the centre.
//
// SPACE (DJM-900NXS2 manual p.15): a reverb. Left: on the mid and low range;
// right: on the mid and high range. More turn is more reverb.
// CRUSH (DJM-900NXS2 manual p.15): left, more distortion; right, a crushed
// sound (fewer bits, a lower sample rate) through a high-pass filter that
// rises.
// PITCH (DDJ-800 manual p.76): left, the pitch descends; right, it rises.
// The range (an octave at the ends) is Mix Two's choice.
// JET and GATE COMP: no manual describes them, so the sound is Mix Two's
// choice. JET is a flanger swept over 4 beats, with negative feedback on
// the left and positive feedback on the right. GATE COMP is a gate on the
// left and a compressor with make-up gain on the right.

#include <memory>

#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/backends/builtin/colorfxcommon.h"
#include "effects/backends/effectprocessor.h"
#include "engine/engine.h"
#include "util/defs.h"
#include "util/samplebuffer.h"

class MixxxPlateX2;

class ColorFxSpaceState : public EffectState {
  public:
    explicit ColorFxSpaceState(const mixxx::EngineParameters& engineParameters);
    ~ColorFxSpaceState() override;
    void clear() {
        low.clear();
        high.clear();
        prevLow = 0;
        prevHigh = 0;
        knob.reset();
        tailSilent = true;
        running = false;
    }

    float sampleRate;
    std::unique_ptr<MixxxPlateX2> pReverb;
    colorfx::Biquad low;  // left: the mid and low range into the reverb
    colorfx::Biquad high; // right: the mid and high range
    CSAMPLE_GAIN prevLow;
    CSAMPLE_GAIN prevHigh;
    colorfx::Knob knob;
    bool tailSilent;
    bool running; // the reverb holds sound
    mixxx::SampleBuffer send;
    mixxx::SampleBuffer wet;
};

class ColorFxSpaceEffect : public EffectProcessorImpl<ColorFxSpaceState> {
  public:
    static QString getId();
    static EffectManifestPointer getManifest();
    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    void processChannel(ColorFxSpaceState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    EngineEffectParameterPointer m_pColor;
};

class ColorFxCrushState : public EffectState {
  public:
    explicit ColorFxCrushState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        clear();
    }
    void clear() {
        highPass.clear();
        knob.reset();
        prevWet = 0;
        prevRight = false;
        holdLeft = 0;
        holdRight = 0;
        holdCount = 0;
    }
    colorfx::Biquad highPass;
    colorfx::Knob knob;
    CSAMPLE prevWet;
    bool prevRight;
    CSAMPLE holdLeft;
    CSAMPLE holdRight;
    int holdCount;
};

class ColorFxCrushEffect : public EffectProcessorImpl<ColorFxCrushState> {
  public:
    static QString getId();
    static EffectManifestPointer getManifest();
    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    void processChannel(ColorFxCrushState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    EngineEffectParameterPointer m_pColor;
};

class ColorFxPitchState : public EffectState {
  public:
    // Choice: the shifter reads two taps that sweep over a 50 ms window.
    static constexpr double kWindowSeconds = 0.05;
    explicit ColorFxPitchState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        // Sized for 96 kHz; read within the window at any rate.
        line.resize(mixxx::EngineParameters(mixxx::audio::SampleRate(96000), kMaxEngineFrames),
                3 * kWindowSeconds);
        clear();
    }
    void clear() {
        line.clear();
        knob.reset();
        prevWet = 0;
        phase = 0;
    }
    beatfx::DelayLine line;
    colorfx::Knob knob;
    CSAMPLE prevWet;
    double phase; // 0..1 over the window
};

class ColorFxPitchEffect : public EffectProcessorImpl<ColorFxPitchState> {
  public:
    static QString getId();
    static EffectManifestPointer getManifest();
    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    void processChannel(ColorFxPitchState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    EngineEffectParameterPointer m_pColor;
};

class ColorFxJetState : public EffectState {
  public:
    explicit ColorFxJetState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        line.resize(mixxx::EngineParameters(mixxx::audio::SampleRate(96000), kMaxEngineFrames),
                0.02);
        clear();
    }
    void clear() {
        line.clear();
        knob.reset();
        prevWet = 0;
        lastLeft = 0;
        lastRight = 0;
        lfo = 0;
    }
    beatfx::DelayLine line;
    colorfx::Knob knob;
    CSAMPLE prevWet;
    CSAMPLE lastLeft; // the last delayed frame, for the feedback
    CSAMPLE lastRight;
    double lfo; // the sweep, 0..1 over 4 beats
};

class ColorFxJetEffect : public EffectProcessorImpl<ColorFxJetState> {
  public:
    static QString getId();
    static EffectManifestPointer getManifest();
    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    void processChannel(ColorFxJetState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    EngineEffectParameterPointer m_pColor;
};

class ColorFxGateCompState : public EffectState {
  public:
    explicit ColorFxGateCompState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        clear();
    }
    void clear() {
        knob.reset();
        prevWet = 0;
        prevRight = false;
        envelope = 0;
        gain = 1;
    }
    colorfx::Knob knob;
    CSAMPLE prevWet;
    bool prevRight;
    CSAMPLE envelope;
    CSAMPLE gain;
};

class ColorFxGateCompEffect : public EffectProcessorImpl<ColorFxGateCompState> {
  public:
    static QString getId();
    static EffectManifestPointer getManifest();
    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    void processChannel(ColorFxGateCompState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    EngineEffectParameterPointer m_pColor;
};
// End of AI-generated text.

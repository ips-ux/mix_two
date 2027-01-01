#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// A test rig for one Mix Two BEAT FX: runs the effect's processChannel
// buffer by buffer with a fixed tempo and, if wanted, a beat grid. The
// "heard" output adds the dry sound when the manifest says that the engine
// adds it (addDryToWet), so a test sees what the DJ hears with the unit's
// mix at 1.

#include <QMap>
#include <QString>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "effects/backends/builtin/beatfxcommon.h"
#include "engine/effects/engineeffectparameter.h"
#include "engine/effects/groupfeaturestate.h"
#include "util/samplebuffer.h"

namespace beatfxtest {

// The state class of an effect, from the signature of its processChannel.
template<class T>
struct StateOf;
template<class E, class S>
struct StateOf<void (E::*)(S*,
        const CSAMPLE*,
        CSAMPLE*,
        const mixxx::EngineParameters&,
        EffectEnableState,
        const GroupFeatureState&)> {
    using type = S;
};

template<class Effect>
using StateFor = typename StateOf<decltype(&Effect::processChannel)>::type;

template<class Effect>
class Rig {
  public:
    using State = StateFor<Effect>;

    Rig(double beatIndex, double depth, int sampleRate = 48000, int bufferFrames = 256)
            : m_engineParameters(mixxx::audio::SampleRate(sampleRate), bufferFrames),
              m_state(m_engineParameters),
              m_input(m_engineParameters.samplesPerBuffer()),
              m_output(m_engineParameters.samplesPerBuffer()) {
        const auto pManifest = Effect::getManifest();
        m_addDry = pManifest->addDryToWet();
        for (const auto& pParameter : pManifest->parameters()) {
            m_parameters.insert(pParameter->id(),
                    EngineEffectParameterPointer(new EngineEffectParameter(pParameter)));
        }
        setBeat(beatIndex);
        setDepth(depth);
        m_effect.loadEngineEffectParameters(m_parameters);
    }

    void setBeat(double index) {
        m_parameters.value(QStringLiteral("beat"))->setValue(index);
    }
    void setDepth(double depth) {
        m_parameters.value(QStringLiteral("depth"))->setValue(depth);
    }
    /// A tempo with no grid position.
    void setBeatLength(double seconds) {
        m_groupFeatures.beat_length = GroupFeatureBeatLength{seconds, 1.0};
        m_beatSeconds = seconds;
    }
    /// A tempo and a beat grid that starts on a beat at the first buffer.
    void setGrid(double seconds) {
        setBeatLength(seconds);
        m_grid = true;
    }
    int bufferFrames() const {
        return m_engineParameters.framesPerBuffer();
    }
    int samplesPerBuffer() const {
        return m_engineParameters.samplesPerBuffer();
    }
    int sampleRate() const {
        return static_cast<int>(m_engineParameters.sampleRate());
    }
    bool addsDry() const {
        return m_addDry;
    }

    /// Runs one buffer of interleaved stereo `pInput` (samplesPerBuffer
    /// samples). Returns the heard output of this buffer.
    const std::vector<float>& run(const float* pInput,
            EffectEnableState enableState = EffectEnableState::Enabled) {
        const int samples = samplesPerBuffer();
        for (int i = 0; i < samples; ++i) {
            m_input[i] = pInput[i];
        }
        if (m_grid) {
            m_beatPosition += bufferFrames() / (m_beatSeconds * sampleRate());
            m_groupFeatures.beat_fraction_buffer_end = m_beatPosition - std::floor(m_beatPosition);
        }
        m_effect.processChannel(&m_state,
                m_input.data(),
                m_output.data(),
                m_engineParameters,
                enableState,
                m_groupFeatures);
        m_heard.resize(samples);
        for (int i = 0; i < samples; ++i) {
            m_heard[i] = m_output[i] + (m_addDry ? m_input[i] : 0.0f);
        }
        return m_heard;
    }

    State& state() {
        return m_state;
    }

  private:
    mixxx::EngineParameters m_engineParameters;
    Effect m_effect;
    State m_state;
    QMap<QString, EngineEffectParameterPointer> m_parameters;
    GroupFeatureState m_groupFeatures;
    mixxx::SampleBuffer m_input;
    mixxx::SampleBuffer m_output;
    std::vector<float> m_heard;
    bool m_addDry = false;
    bool m_grid = false;
    double m_beatSeconds = 0.5;
    double m_beatPosition = 0;
};

/// A sine on both channels, buffer by buffer, with no break between buffers.
class Sine {
  public:
    Sine(double hz, double amplitude, int sampleRate, double startPhase = 0)
            : m_step(2 * M_PI * hz / sampleRate),
              m_amplitude(amplitude),
              m_phase(startPhase) {
    }
    std::vector<float> next(int frames) {
        std::vector<float> out(frames * 2);
        for (int f = 0; f < frames; ++f) {
            const auto v = static_cast<float>(m_amplitude * std::sin(m_phase));
            out[f * 2] = v;
            out[f * 2 + 1] = v;
            m_phase += m_step;
        }
        return out;
    }
    /// The largest change from one sample to the next.
    double maxStep() const {
        return m_amplitude * m_step;
    }

  private:
    double m_step;
    double m_amplitude;
    double m_phase;
};

/// Pink-like noise (white noise through a one-pole low-pass, scaled), with a
/// fixed seed, different on the two channels.
class Noise {
  public:
    explicit Noise(double peak)
            : m_peak(peak) {
    }
    std::vector<float> next(int frames) {
        std::vector<float> out(frames * 2);
        for (int f = 0; f < frames; ++f) {
            for (int c = 0; c < 2; ++c) {
                m_lp[c] += 0.2 * (white() - m_lp[c]);
                const double v = std::clamp(m_lp[c] * 3.0, -1.0, 1.0);
                out[f * 2 + c] = static_cast<float>(v * m_peak);
            }
        }
        return out;
    }

  private:
    double white() {
        m_seed ^= m_seed << 13;
        m_seed ^= m_seed >> 17;
        m_seed ^= m_seed << 5;
        return (m_seed / 4294967295.0) * 2.0 - 1.0;
    }
    double m_peak;
    uint32_t m_seed = 0x12345678u;
    double m_lp[2] = {0, 0};
};

/// The largest sample-to-sample change on either channel inside `buffer`,
/// and from `previous` (the last frame before it, as left/right) to its first
/// frame.
inline double maxStep(const std::vector<float>& buffer, const float* pPrevious = nullptr) {
    double result = 0;
    const int frames = static_cast<int>(buffer.size() / 2);
    for (int c = 0; c < 2; ++c) {
        if (pPrevious && frames > 0) {
            result = std::max(result, std::abs(static_cast<double>(buffer[c]) - pPrevious[c]));
        }
        for (int f = 1; f < frames; ++f) {
            result = std::max(result,
                    std::abs(static_cast<double>(buffer[f * 2 + c]) - buffer[(f - 1) * 2 + c]));
        }
    }
    return result;
}

} // namespace beatfxtest
// End of AI-generated text.

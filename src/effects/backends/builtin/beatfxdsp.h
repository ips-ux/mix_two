#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: small DSP parts that the BEAT FX share. Everything here is
// inline, allocates nothing and takes no lock, so it is safe on the audio
// thread. Times are in seconds, so a part sounds the same at 44.1, 48 and
// 96 kHz.

#include <algorithm>
#include <cmath>

#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/defs.h"
#include "util/types.h"

namespace beatfx {

/// The coefficient of a one-pole smoother with the time constant `seconds`:
/// after `seconds` the smoother has moved 63.2 % of the way to its target.
inline double onePoleCoefficient(double seconds, double sampleRate) {
    if (seconds <= 0 || sampleRate <= 0) {
        return 1.0;
    }
    return 1.0 - std::exp(-1.0 / (seconds * sampleRate));
}

/// Whole frames for `seconds`, at least 1.
inline int framesFor(double seconds, double sampleRate) {
    return std::max(1, static_cast<int>(std::lround(seconds * sampleRate)));
}

// fadeWetToDry() is in beatfxcommon.h, which every BEAT FX includes.

/// The PolyBLEP correction of a sawtooth reset: subtract it from a naive
/// saw (2 * phase - 1) so that the jump at the reset is band-limited and
/// aliases much less. `phase` is 0..1, `dt` the phase step per sample.
inline double polyBlep(double phase, double dt) {
    if (dt <= 0) {
        return 0;
    }
    if (phase < dt) {
        const double t = phase / dt;
        return t + t - t * t - 1.0;
    }
    if (phase > 1.0 - dt) {
        const double t = (phase - 1.0) / dt;
        return t * t + t + t + 1.0;
    }
    return 0;
}

/// Limits how fast a value may change: at most `maxStep` per call. A sweep
/// that is slower than the limit passes unchanged; a jump (for example after
/// a new BEAT value) becomes a short glide.
class SlewLimiter {
  public:
    void clear() {
        m_primed = false;
    }
    double next(double target, double maxStep) {
        if (!m_primed) {
            m_value = target;
            m_primed = true;
            return m_value;
        }
        m_value += std::clamp(target - m_value, -maxStep, maxStep);
        return m_value;
    }

  private:
    double m_value = 0;
    bool m_primed = false;
};

/// Removes the step when an output jumps (a loop that starts again, a new
/// recording): `jump()` takes the last sample that was heard and the new
/// sample, and `apply()` adds the difference to the new sound and lets it
/// fade with a time constant of `kSeconds`.
class Declicker {
  public:
    static constexpr double kSeconds = 0.002;

    void clear() {
        m_left = m_right = 0;
    }
    /// `from` is the last output of apply() (or the last sample heard), `to`
    /// the new sample before apply().
    void jump(CSAMPLE fromLeft, CSAMPLE fromRight, CSAMPLE toLeft, CSAMPLE toRight) {
        m_left = fromLeft - toLeft;
        m_right = fromRight - toRight;
    }
    void apply(CSAMPLE* pLeft, CSAMPLE* pRight, double sampleRate) {
        *pLeft += m_left;
        *pRight += m_right;
        const auto keep = static_cast<CSAMPLE>(1.0 - onePoleCoefficient(kSeconds, sampleRate));
        m_left *= keep;
        m_right *= keep;
        if (std::abs(m_left) < 1e-9f) {
            m_left = 0;
        }
        if (std::abs(m_right) < 1e-9f) {
            m_right = 0;
        }
    }

  private:
    CSAMPLE m_left = 0;
    CSAMPLE m_right = 0;
};

/// Moves a delay read point to a new delay time. A small change (a tempo
/// that moves) glides inside one buffer. A large change (a new BEAT value)
/// crossfades from the old read point to the new one over `kSeconds`, with
/// equal power, so the repeats do not chirp or click.
class TapCrossfader {
  public:
    static constexpr double kSeconds = 0.020;
    // A change up to this share of the delay glides instead of crossfading.
    static constexpr double kGlideShare = 0.01;

    void clear() {
        m_current = 0;
        m_next = 0;
        m_position = 0;
        m_fading = false;
        m_glide = 0;
    }
    bool fading() const {
        return m_fading;
    }
    double current() const {
        return m_current;
    }

    /// Call once per buffer with the wanted delay in frames.
    void beginBuffer(double targetFrames, int frames, double sampleRate) {
        m_glide = 0;
        if (m_current <= 0) {
            m_current = targetFrames;
            return;
        }
        m_step = 1.0 / std::max(1.0, kSeconds * sampleRate);
        if (m_fading) {
            // A fade runs: it ends first, then the next buffer starts the
            // next change.
            return;
        }
        const double difference = targetFrames - m_current;
        if (std::abs(difference) <= std::max(1.0, m_current * kGlideShare)) {
            m_glide = frames > 0 ? difference / frames : 0;
        } else {
            m_next = targetFrames;
            m_position = 0;
            m_fading = true;
        }
    }

    /// Per frame: the two read delays and their gains. With no fade the
    /// second gain is 0.
    void next(double* pCurrent, double* pNext, CSAMPLE* pCurrentGain, CSAMPLE* pNextGain) {
        m_current += m_glide;
        *pCurrent = m_current;
        *pNext = m_next;
        if (!m_fading) {
            *pCurrentGain = 1;
            *pNextGain = 0;
            return;
        }
        m_position += m_step;
        if (m_position >= 1) {
            m_current = m_next;
            m_fading = false;
            *pCurrent = m_current;
            *pCurrentGain = 1;
            *pNextGain = 0;
            return;
        }
        const double angle = m_position * M_PI / 2;
        *pCurrentGain = static_cast<CSAMPLE>(std::cos(angle));
        *pNextGain = static_cast<CSAMPLE>(std::sin(angle));
    }

    /// Per frame: reads `line` through the crossfade.
    void read(const DelayLine& line, CSAMPLE* pLeft, CSAMPLE* pRight) {
        double a, b;
        CSAMPLE ga, gb;
        next(&a, &b, &ga, &gb);
        line.read(a, pLeft, pRight);
        if (gb > 0) {
            CSAMPLE l, r;
            line.read(b, &l, &r);
            *pLeft = *pLeft * ga + l * gb;
            *pRight = *pRight * ga + r * gb;
        }
    }

  private:
    double m_current = 0;
    double m_next = 0;
    double m_position = 0;
    double m_step = 0;
    double m_glide = 0;
    bool m_fading = false;
};

/// A stereo state-variable filter (topology-preserving transform, after
/// Simper / Zavalishin): low-pass, band-pass and high-pass from one state,
/// stable when the cutoff moves fast. set() may run every sample.
class Svf {
  public:
    enum class Mode {
        LowPass,
        BandPass,
        HighPass,
    };

    void clear() {
        m_ic1[0] = m_ic1[1] = m_ic2[0] = m_ic2[1] = 0;
    }
    void set(double hz, double q, double sampleRate) {
        const double limited = std::clamp(hz, 10.0, 0.45 * sampleRate);
        const double g = std::tan(M_PI * limited / sampleRate);
        m_k = 1.0 / std::max(0.05, q);
        m_a1 = 1.0 / (1.0 + g * (g + m_k));
        m_a2 = g * m_a1;
        m_a3 = g * m_a2;
    }
    void process(Mode mode, CSAMPLE* pLeft, CSAMPLE* pRight) {
        *pLeft = static_cast<CSAMPLE>(processOne(mode, *pLeft, 0));
        *pRight = static_cast<CSAMPLE>(processOne(mode, *pRight, 1));
    }

  private:
    double processOne(Mode mode, double v0, int c) {
        const double v3 = v0 - m_ic2[c];
        const double v1 = m_a1 * m_ic1[c] + m_a2 * v3;
        const double v2 = m_ic2[c] + m_a2 * m_ic1[c] + m_a3 * v3;
        m_ic1[c] = 2 * v1 - m_ic1[c];
        m_ic2[c] = 2 * v2 - m_ic2[c];
        switch (mode) {
        case Mode::LowPass:
            return v2;
        case Mode::BandPass:
            return v1;
        case Mode::HighPass:
        default:
            return v0 - m_k * v1 - v2;
        }
    }

    double m_ic1[2] = {0, 0};
    double m_ic2[2] = {0, 0};
    double m_k = 1.4142;
    double m_a1 = 1;
    double m_a2 = 0;
    double m_a3 = 0;
};

/// A bit crusher: holds each sample for 1 / `rate` seconds (sample-rate
/// reduction) and rounds it to `bits` bits.
class Crusher {
  public:
    void clear() {
        m_phase = 1.0;
        m_left = m_right = 0;
    }
    void process(double rate, int bits, double sampleRate, CSAMPLE* pLeft, CSAMPLE* pRight) {
        m_phase += rate / sampleRate;
        if (m_phase >= 1.0) {
            m_phase -= std::floor(m_phase);
            const double steps = std::ldexp(1.0, bits - 1);
            m_left = static_cast<CSAMPLE>(std::round(*pLeft * steps) / steps);
            m_right = static_cast<CSAMPLE>(std::round(*pRight * steps) / steps);
        }
        *pLeft = m_left;
        *pRight = m_right;
    }

  private:
    double m_phase = 1.0;
    CSAMPLE m_left = 0;
    CSAMPLE m_right = 0;
};

/// A pitch shifter for inserts (UP / DOWN ECHO, SPIRAL UP / DOWN, REVERB UP
/// / DOWN): two read voices on a short delay line, half a window apart,
/// each faded with a Hann window (the two windows add up to 1). A voice
/// whose delay changes by (1 - ratio) per frame reads at `ratio` times the
/// speed, so the pitch moves by that ratio. The latency is about half the
/// window (20 ms).
class DopplerPitchShifter {
  public:
    static constexpr double kWindowSeconds = 0.040;

    void resize(const mixxx::EngineParameters& engineParameters) {
        m_line.resize(engineParameters, kWindowSeconds + 0.010);
        clear();
    }
    void clear() {
        m_line.clear();
        m_phase = 0;
    }
    void process(double ratio, double sampleRate, CSAMPLE* pLeft, CSAMPLE* pRight) {
        m_line.write(*pLeft, *pRight);
        const double window = kWindowSeconds * sampleRate;
        m_phase += (1.0 - ratio) / window;
        m_phase -= std::floor(m_phase);
        CSAMPLE left = 0;
        CSAMPLE right = 0;
        for (int v = 0; v < 2; ++v) {
            double p = m_phase + 0.5 * v;
            p -= std::floor(p);
            const double s = std::sin(M_PI * p);
            const auto gain = static_cast<CSAMPLE>(s * s);
            CSAMPLE l, r;
            m_line.read(1.0 + p * window, &l, &r);
            left += l * gain;
            right += r * gain;
        }
        *pLeft = left;
        *pRight = right;
    }

  private:
    DelayLine m_line;
    double m_phase = 0;
};

} // namespace beatfx
// End of AI-generated text.

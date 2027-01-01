#pragma once

// Mix Two: shared pieces of the Pioneer-style SOUND COLOR FX (DJM-900NXS2
// manual p.15, DDJ-800 manual p.76 as the written spec). Each has one
// control, COLOR: centre-detented, no effect at the centre, one behaviour
// to the left and another to the right.

#include <algorithm>
#include <cmath>

#include "effects/backends/effectmanifest.h"
#include "effects/backends/effectprocessor.h"
#include "util/types.h"

namespace colorfx {

inline void setCommonManifest(const EffectManifestPointer& pManifest,
        const QString& id,
        const QString& name,
        const QString& description,
        const QString& colorDescription) {
    pManifest->setAddDryToWet(false);
    // AI-generated (Claude Code). Start of AI-generated text.
    // The engine fades between the dry sound and the effect sound when an
    // effect is switched on or off (one buffer), so the effects do not.
    pManifest->setEffectRampsFromDry(false);
    // End of AI-generated text.
    pManifest->setId(id);
    pManifest->setName(name);
    pManifest->setShortName(name);
    pManifest->setAuthor("Mix Two");
    pManifest->setVersion("1.0");
    pManifest->setDescription(description);

    EffectManifestParameterPointer color = pManifest->addParameter();
    color->setId("color");
    color->setName(QObject::tr("Color"));
    color->setShortName(QObject::tr("Color"));
    color->setDescription(colorDescription);
    color->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    color->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    color->setNeutralPointOnScale(0.5);
    color->setDefaultLinkType(EffectManifestParameter::LinkType::Linked);
    color->setRange(0.0, 0.5, 1.0);
}

/// How far the knob is from the centre, 0..1, and which side.
struct Turn {
    double amount; // 0 at the centre, 1 at either end
    bool right;
};

inline Turn turn(double color) {
    if (color >= 0.5) {
        return {std::min(1.0, (color - 0.5) * 2.0), true};
    }
    return {std::min(1.0, (0.5 - color) * 2.0), false};
}

/// Log sweep between two frequencies: t = 0 gives `from`, 1 gives `to`.
inline double sweepHz(double from, double to, double t) {
    return from * std::pow(to / from, t);
}

// AI-generated (Claude Code). Start of AI-generated text.
// The effects work in blocks of kBlockFrames frames: the knob is smoothed
// and the filter coefficients are computed once per block, so a fast turn
// moves in steps of 0.7 ms (at 48 kHz) and not of one whole buffer.
constexpr int kBlockFrames = 32;
// Choice: the knob follows the controller with a time constant of 10 ms.
constexpr double kKnobSeconds = 0.010;
// Choice: the centre dead zone is 1 % of the turn (COLOR within 0.005 of
// 0.5), so a knob that rests in its detent is a true bypass.
constexpr double kDeadZone = 0.01;

/// The smoothed COLOR knob of one effect state.
class Knob {
  public:
    void reset() {
        m_started = false;
    }
    /// Moves the value towards `target` by one block of `frames` frames and
    /// returns it. The first call after reset() jumps to the target (the
    /// engine fades the effect in).
    double step(double target, int frames, double sampleRate) {
        if (!m_started) {
            m_value = target;
            m_started = true;
            return m_value;
        }
        const double a = 1.0 - std::exp(-frames / (kKnobSeconds * sampleRate));
        m_value += (target - m_value) * a;
        if (std::abs(target - m_value) < 1e-6) {
            m_value = target;
        }
        return m_value;
    }
    /// True when the knob rests in the centre dead zone.
    bool atCentre() const {
        return m_started && std::abs(m_value - 0.5) * 2.0 <= kDeadZone;
    }
    double value() const {
        return m_value;
    }
    /// False until the first step() after reset().
    bool started() const {
        return m_started;
    }

  private:
    double m_value = 0.5;
    bool m_started = false;
};

/// How much of the effect sound is heard, 0..1: 0 in the dead zone, then an
/// S-curve up to 1 over `span` of the turn. So the effect comes in from the
/// centre without a step.
inline double wetWeight(double amount, double span) {
    if (amount <= kDeadZone) {
        return 0.0;
    }
    const double x = std::min(1.0, (amount - kDeadZone) / span);
    return x * x * (3.0 - 2.0 * x);
}
// End of AI-generated text.

/// A second-order biquad filter for one stereo channel pair (direct form I).
class Biquad {
  public:
    enum class Type {
        LowPass,
        HighPass,
        BandPass,
    };

    void set(Type type, double hz, double q, double sampleRate) {
        const double w = 2.0 * M_PI * std::min(hz, sampleRate * 0.45) / sampleRate;
        const double c = std::cos(w);
        const double s = std::sin(w);
        const double alpha = s / (2.0 * q);
        double b0, b1, b2;
        switch (type) {
        case Type::LowPass:
            b0 = (1 - c) / 2;
            b1 = 1 - c;
            b2 = (1 - c) / 2;
            break;
        case Type::HighPass:
            b0 = (1 + c) / 2;
            b1 = -(1 + c);
            b2 = (1 + c) / 2;
            break;
        default:
            b0 = alpha;
            b1 = 0;
            b2 = -alpha;
            break;
        }
        const double a0 = 1 + alpha;
        m_b0 = static_cast<CSAMPLE>(b0 / a0);
        m_b1 = static_cast<CSAMPLE>(b1 / a0);
        m_b2 = static_cast<CSAMPLE>(b2 / a0);
        m_a1 = static_cast<CSAMPLE>(-2 * c / a0);
        m_a2 = static_cast<CSAMPLE>((1 - alpha) / a0);
    }

    void clear() {
        for (int ch = 0; ch < 2; ++ch) {
            m_x[ch][0] = m_x[ch][1] = 0;
            m_y[ch][0] = m_y[ch][1] = 0;
        }
    }

    /// Processes one frame in place (left, right).
    void run(CSAMPLE* pLeft, CSAMPLE* pRight) {
        *pLeft = step(0, *pLeft);
        *pRight = step(1, *pRight);
    }

  private:
    CSAMPLE step(int ch, CSAMPLE x) {
        const CSAMPLE y = m_b0 * x + m_b1 * m_x[ch][0] + m_b2 * m_x[ch][1] -
                m_a1 * m_y[ch][0] - m_a2 * m_y[ch][1];
        m_x[ch][1] = m_x[ch][0];
        m_x[ch][0] = x;
        m_y[ch][1] = m_y[ch][0];
        m_y[ch][0] = y;
        return y;
    }

    CSAMPLE m_b0 = 1, m_b1 = 0, m_b2 = 0, m_a1 = 0, m_a2 = 0;
    CSAMPLE m_x[2][2] = {{0, 0}, {0, 0}};
    CSAMPLE m_y[2][2] = {{0, 0}, {0, 0}};
};

inline CSAMPLE clampSample(CSAMPLE value) {
    return value > 1.0f ? 1.0f : (value < -1.0f ? -1.0f : value);
}

} // namespace colorfx

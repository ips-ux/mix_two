#include "engine/enginetalkoverducking.h"

#include <algorithm>
#include <cmath>

#include "control/controllinpotmeter.h"
#include "control/controlproxy.h"
#include "moc_enginetalkoverducking.cpp"
#include "util/math.h"

namespace {

constexpr CSAMPLE kDuckThreshold = 0.1f;

// AI-generated (Claude Code). Start of AI-generated text.
// NORMAL and ADVANCED: a microphone sample of -10 dBFS or more starts the
// talk over (rekordbox and DJM-900NXS2 manuals). The peak of each sample is
// used, so the left and right channels cannot cancel each other.
constexpr CSAMPLE kTalkoverThreshold = 0.31622777f;
// The times are Mix Two's choice; the manuals do not give them.
constexpr double kTalkoverAttackSeconds = 0.05;
constexpr double kTalkoverReleaseSeconds = 0.5;
// ADVANCED: the mid range around 1 kHz, about 350 Hz to 2.9 kHz at Q 0.5.
// Mix Two's choice; the manuals give only a picture.
constexpr double kAdvancedCenterHz = 1000.0;
constexpr double kAdvancedQ = 0.5;
// The filter gain changes in steps of this many frames.
constexpr std::size_t kAdvancedBlockFrames = 64;

int validTalkoverLevelDb(double value) {
    const auto& levels = EngineTalkoverDucking::kTalkoverLevelsDb;
    const auto it = std::find(levels.begin(), levels.end(), value);
    return it == levels.end() ? EngineTalkoverDucking::kDefaultTalkoverLevelDb : *it;
}
// End of AI-generated text.

} // namespace

EngineTalkoverDucking::EngineTalkoverDucking(
        UserSettingsPointer pConfig, const QString& group)
        : EngineSideChainCompressor(group),
          m_pConfig(pConfig),
          m_group(group),
          m_duckLevel(ConfigKey(group, QStringLiteral("duckLevel"))) {
    m_pSampleRate = new ControlProxy(QStringLiteral("[App]"), QStringLiteral("samplerate"), this);
    m_pSampleRate->connectValueChanged(this,
            &EngineTalkoverDucking::slotSampleRateChanged,
            Qt::DirectConnection);

    m_pDuckStrength = new ControlPotmeter(ConfigKey(m_group, "duckStrength"), 0.0, 1.0);
    m_pDuckStrength->set(
            m_pConfig->getValue<double>(ConfigKey(m_group, "duckStrength"), 90) / 100);
    connect(m_pDuckStrength, &ControlObject::valueChanged,
            this, &EngineTalkoverDucking::slotDuckStrengthChanged,
            Qt::DirectConnection);

    // We only allow the strength to be configurable for now.  The next most likely
    // candidate for customization is the threshold, which may be too low for
    // noisy club situations.
    setParameters(
            kDuckThreshold,
            static_cast<CSAMPLE>(m_pDuckStrength->get()),
            static_cast<unsigned int>(m_pSampleRate->get() / 2 * .1),
            static_cast<unsigned int>(m_pSampleRate->get() / 2));

    m_pTalkoverDucking = new ControlPushButton(ConfigKey(m_group, "talkoverDucking"));
    // AI-generated (Claude Code). Start of AI-generated text.
    // Mix Two: five modes (NORMAL and ADVANCED added).
    // End of AI-generated text.
    m_pTalkoverDucking->setBehavior(mixxx::control::ButtonMode::Toggle, 5);
    m_pTalkoverDucking->set(
            m_pConfig->getValue<double>(
                ConfigKey(m_group, "duckMode"), AUTO));
    connect(m_pTalkoverDucking, &ControlObject::valueChanged,
            this, &EngineTalkoverDucking::slotDuckModeChanged,
            Qt::DirectConnection);

    // AI-generated (Claude Code). Start of AI-generated text.
    // Mix Two: the talk over level, saved at each change. A saved value that
    // is not one of the four steps gives the default.
    const ConfigKey levelKey = m_duckLevel.getKey();
    m_duckLevel.set(validTalkoverLevelDb(
            m_pConfig->getValue<double>(levelKey, kDefaultTalkoverLevelDb)));
    connect(
            &m_duckLevel,
            &ControlObject::valueChanged,
            this,
            [this, levelKey](double value) {
                m_pConfig->set(levelKey, ConfigValue(validTalkoverLevelDb(value)));
            },
            Qt::DirectConnection);
    // End of AI-generated text.
}

EngineTalkoverDucking::~EngineTalkoverDucking() {
    m_pConfig->set(ConfigKey(m_group, "duckStrength"), ConfigValue(m_pDuckStrength->get() * 100));
    m_pConfig->set(ConfigKey(m_group, "duckMode"), ConfigValue(m_pTalkoverDucking->get()));

    delete m_pDuckStrength;
    delete m_pTalkoverDucking;
}

void EngineTalkoverDucking::slotSampleRateChanged(double samplerate) {
    setParameters(
            kDuckThreshold,
            static_cast<CSAMPLE>(m_pDuckStrength->get()),
            static_cast<unsigned int>(samplerate / 2 * .1),
            static_cast<unsigned int>(samplerate / 2));
}

void EngineTalkoverDucking::slotDuckStrengthChanged(double strength) {
    setParameters(kDuckThreshold,
            static_cast<CSAMPLE>(strength),
            static_cast<unsigned int>(m_pSampleRate->get() / 2 * .1),
            static_cast<unsigned int>(m_pSampleRate->get() / 2));
    m_pConfig->set(ConfigKey(m_group, "duckStrength"), ConfigValue(strength * 100));
}

void EngineTalkoverDucking::slotDuckModeChanged(double mode) {
   m_pConfig->set(ConfigKey(m_group, "duckMode"), ConfigValue(mode));
}

// AI-generated (Claude Code). Start of AI-generated text.
void EngineTalkoverDucking::processKey(
        const CSAMPLE* pIn, std::size_t bufferSize, bool hasActiveTalkover) {
    m_audioMode = getMode();
    if (m_audioMode != NORMAL && m_audioMode != ADVANCED) {
        m_talkoverGain = 1.0f;
        m_advancedFrom = 1.0f;
        m_advancedTo = 1.0f;
    }
    switch (m_audioMode) {
    case AUTO:
        EngineSideChainCompressor::processKey(pIn, bufferSize);
        break;
    case MANUAL:
        setAboveThreshold(hasActiveTalkover);
        break;
    case NORMAL:
    case ADVANCED:
        m_talkoverTriggered = false;
        for (std::size_t i = 0; i < bufferSize; ++i) {
            if (std::fabs(pIn[i]) >= kTalkoverThreshold) {
                m_talkoverTriggered = true;
                break;
            }
        }
        break;
    case OFF:
    default:
        setAboveThreshold(false);
        break;
    }
}

CSAMPLE_GAIN EngineTalkoverDucking::rampTalkoverGain(int numFrames) {
    const auto duckGain = static_cast<CSAMPLE_GAIN>(
            db2ratio(static_cast<double>(validTalkoverLevelDb(m_duckLevel.get()))));
    const CSAMPLE_GAIN target = m_talkoverTriggered ? duckGain : 1.0f;
    const bool attacking = target < m_talkoverGain;
    const double seconds = attacking ? kTalkoverAttackSeconds : kTalkoverReleaseSeconds;
    const double rampFrames = std::max(1.0, m_pSampleRate->get() * seconds);
    // A full ramp goes from 1 to the lowest level (-24 dB) in the given time.
    constexpr CSAMPLE_GAIN kFullRange = 1.0f - 0.063095734f;
    const auto change = static_cast<CSAMPLE_GAIN>(kFullRange * numFrames / rampFrames);
    m_talkoverGain = attacking ? std::max(target, m_talkoverGain - change)
                               : std::min(target, m_talkoverGain + change);
    return m_talkoverGain;
}
// End of AI-generated text.

CSAMPLE EngineTalkoverDucking::getGain(int numFrames) {
    // Apply microphone ducking.
    switch (m_audioMode) {
    case EngineTalkoverDucking::OFF:
        return 1.0f;
    case EngineTalkoverDucking::AUTO:
    case EngineTalkoverDucking::MANUAL:
        return static_cast<CSAMPLE>(calculateCompressedGain(numFrames));
    // AI-generated (Claude Code). Start of AI-generated text.
    case EngineTalkoverDucking::NORMAL:
        return rampTalkoverGain(numFrames);
    case EngineTalkoverDucking::ADVANCED:
        // The whole sound stays; processAdvanced() lowers the mid range.
        m_advancedFrom = m_talkoverGain;
        m_advancedTo = rampTalkoverGain(numFrames);
        return 1.0f;
    // End of AI-generated text.
    default:
        return 1.0f;
    }
}

// AI-generated (Claude Code). Start of AI-generated text.
void EngineTalkoverDucking::setPeakingCoefficients(double dB) {
    double sampleRate = m_pSampleRate->get();
    if (sampleRate <= 0) {
        sampleRate = 44100;
    }
    const double a = std::pow(10.0, dB / 40.0);
    const double w0 = 2 * M_PI * kAdvancedCenterHz / sampleRate;
    const double alpha = std::sin(w0) / (2 * kAdvancedQ);
    const double cosW0 = std::cos(w0);
    const double a0 = 1 + alpha / a;
    m_b0 = (1 + alpha * a) / a0;
    m_b1 = -2 * cosW0 / a0;
    m_b2 = (1 - alpha * a) / a0;
    m_a1 = -2 * cosW0 / a0;
    m_a2 = (1 - alpha / a) / a0;
}

void EngineTalkoverDucking::processAdvanced(CSAMPLE* pInOut, std::size_t bufferSize) {
    const std::size_t frames = bufferSize / 2;
    if (m_audioMode != ADVANCED || (m_advancedFrom == 1.0f && m_advancedTo == 1.0f)) {
        // No filter: the sound passes bit-exact. The filter history follows
        // the input, so that the next start has no step.
        if (frames >= 2) {
            for (std::size_t c = 0; c < 2; ++c) {
                m_x1[c] = m_y1[c] = pInOut[(frames - 1) * 2 + c];
                m_x2[c] = m_y2[c] = pInOut[(frames - 2) * 2 + c];
            }
        }
        return;
    }
    for (std::size_t start = 0; start < frames; start += kAdvancedBlockFrames) {
        const std::size_t end = std::min(frames, start + kAdvancedBlockFrames);
        const double position = (start + end) / 2.0 / frames;
        const double gain = m_advancedFrom + (m_advancedTo - m_advancedFrom) * position;
        setPeakingCoefficients(ratio2db(gain));
        for (std::size_t i = start; i < end; ++i) {
            for (std::size_t c = 0; c < 2; ++c) {
                const double x = pInOut[i * 2 + c];
                const double y = m_b0 * x + m_b1 * m_x1[c] + m_b2 * m_x2[c] -
                        m_a1 * m_y1[c] - m_a2 * m_y2[c];
                m_x2[c] = m_x1[c];
                m_x1[c] = x;
                m_y2[c] = m_y1[c];
                m_y1[c] = y;
                pInOut[i * 2 + c] = static_cast<CSAMPLE>(y);
            }
        }
    }
}
// End of AI-generated text.

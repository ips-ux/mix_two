#pragma once

#include <array>

#include "control/controlpushbutton.h"
#include "engine/enginesidechaincompressor.h"

class ControlProxy;
class ControlPotmeter;

class EngineTalkoverDucking : public QObject, public EngineSideChainCompressor {
  Q_OBJECT
  public:

    // Stored in mixxx.cfg ([Master],duckMode): append only.
    enum TalkoverDuckSetting {
        OFF = 0,
        AUTO,
        MANUAL,
        // AI-generated (Claude Code). Start of AI-generated text.
        // Mix Two: the two TALK OVER modes of rekordbox and the DJM-900NXS2.
        // They lower the other channels by the talk over level when the
        // microphone signal is -10 dB or more. NORMAL lowers the whole sound,
        // ADVANCED only the mid range.
        NORMAL,
        ADVANCED,
        // End of AI-generated text.
    };

    // AI-generated (Claude Code). Start of AI-generated text.
    static constexpr std::array<int, 4> kTalkoverLevelsDb{-6, -12, -18, -24};
    static constexpr int kDefaultTalkoverLevelDb = -18;
    // End of AI-generated text.

    EngineTalkoverDucking(UserSettingsPointer pConfig, const QString& group);
    virtual ~EngineTalkoverDucking();

    TalkoverDuckSetting getMode() const {
        return static_cast<TalkoverDuckSetting>(int(m_pTalkoverDucking->get()));
    }

    // AI-generated (Claude Code). Start of AI-generated text.
    /// Call once per buffer before getGain(): pIn is the microphone mix,
    /// hasActiveTalkover says that a microphone is on (MANUAL mode).
    void processKey(const CSAMPLE* pIn, std::size_t bufferSize, bool hasActiveTalkover);
    // End of AI-generated text.
    CSAMPLE getGain(int numFrames);
    // AI-generated (Claude Code). Start of AI-generated text.
    /// ADVANCED mode: lowers the mid range of pInOut (the main mix without
    /// the microphone). Call after getGain(); does nothing in other modes.
    void processAdvanced(CSAMPLE* pInOut, std::size_t bufferSize);
    // End of AI-generated text.

  public slots:
    void slotSampleRateChanged(double);
    void slotDuckStrengthChanged(double);
    void slotDuckModeChanged(double);

  private:
    // AI-generated (Claude Code). Start of AI-generated text.
    CSAMPLE_GAIN rampTalkoverGain(int numFrames);
    void setPeakingCoefficients(double dB);
    // End of AI-generated text.

    UserSettingsPointer m_pConfig;
    const QString m_group;

    ControlProxy* m_pSampleRate;
    ControlPotmeter* m_pDuckStrength;
    ControlPushButton* m_pTalkoverDucking;
    // AI-generated (Claude Code). Start of AI-generated text.
    // [Master],duckLevel: the talk over level in dB, saved.
    ControlObject m_duckLevel;

    TalkoverDuckSetting m_audioMode = AUTO;
    bool m_talkoverTriggered = false;
    CSAMPLE_GAIN m_talkoverGain = 1.0f;
    // ADVANCED: the gain at the start and at the end of this buffer.
    CSAMPLE_GAIN m_advancedFrom = 1.0f;
    CSAMPLE_GAIN m_advancedTo = 1.0f;
    // A peaking filter (RBJ cookbook), Direct Form I, per stereo channel.
    double m_b0 = 1.0;
    double m_b1 = 0.0;
    double m_b2 = 0.0;
    double m_a1 = 0.0;
    double m_a2 = 0.0;
    std::array<double, 2> m_x1{};
    std::array<double, 2> m_x2{};
    std::array<double, 2> m_y1{};
    std::array<double, 2> m_y2{};
    // End of AI-generated text.
};

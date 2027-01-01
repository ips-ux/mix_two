// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: TALK OVER Normal and Advanced, as in rekordbox and on the
// DJM-900NXS2: the other channels go down by the talk over level
// (-6 / -12 / -18 / -24 dB) when the microphone is -10 dB or more.
#include "engine/enginetalkoverducking.h"

#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "control/controlobject.h"
#include "control/pollingcontrolproxy.h"
#include "test/mixxxtest.h"
#include "util/math.h"

namespace {
constexpr int kSampleRate = 48000;
constexpr int kSettleFrames = 48000;
const QString kGroup = QStringLiteral("[TestTalkover]");
const ConfigKey kLevelKey(kGroup, QStringLiteral("duckLevel"));
const ConfigKey kModeKey(kGroup, QStringLiteral("duckMode"));

class EngineTalkoverDuckingTest : public MixxxTest {
  protected:
    EngineTalkoverDuckingTest()
            : m_sampleRate(ConfigKey(QStringLiteral("[App]"), QStringLiteral("samplerate"))) {
        m_sampleRate.set(kSampleRate);
        config()->set(kModeKey, ConfigValue(EngineTalkoverDucking::NORMAL));
    }

    static CSAMPLE gainFor(EngineTalkoverDucking& ducking, CSAMPLE left, CSAMPLE right) {
        const CSAMPLE key[] = {0.0f, 0.0f, left, right};
        ducking.processKey(key, 4, true);
        return ducking.getGain(kSettleFrames);
    }

    // ADVANCED: the level of a sine in the main mix after the talk over, in dB.
    static double advancedDb(EngineTalkoverDucking& ducking, double frequency, CSAMPLE mic) {
        constexpr std::size_t kFrames = 1024;
        const CSAMPLE key[] = {mic, mic};
        std::vector<CSAMPLE> buffer(kFrames * 2);
        double inputPower = 0;
        double outputPower = 0;
        std::size_t frame = 0;
        for (int i = 0; i < 80; ++i) {
            ducking.processKey(key, 2, true);
            EXPECT_EQ(1.0f, ducking.getGain(kFrames));
            for (std::size_t j = 0; j < kFrames; ++j, ++frame) {
                const auto value = static_cast<CSAMPLE>(
                        0.5 * std::sin(2 * M_PI * frequency * frame / kSampleRate));
                buffer[j * 2] = value;
                buffer[j * 2 + 1] = value;
                if (i >= 40) {
                    inputPower += 2.0 * value * value;
                }
            }
            ducking.processAdvanced(buffer.data(), buffer.size());
            if (i >= 40) {
                for (const CSAMPLE value : buffer) {
                    outputPower += value * value;
                }
            }
        }
        return ratio2db(std::sqrt(outputPower / inputPower));
    }

  private:
    ControlObject m_sampleRate;
};

struct LevelStep {
    int decibels;
    CSAMPLE gain;
};

class EngineTalkoverLevelTest : public EngineTalkoverDuckingTest,
                                public testing::WithParamInterface<LevelStep> {};

TEST_P(EngineTalkoverLevelTest, NormalUsesSelectedStepOnlyAboveMinusTenDecibels) {
    const auto [decibels, gain] = GetParam();
    config()->set(kLevelKey, ConfigValue(decibels));
    EngineTalkoverDucking ducking(config(), kGroup);

    EXPECT_FLOAT_EQ(gainFor(ducking, 0.316f, 0.316f), 1.0f);
    EXPECT_NEAR(gainFor(ducking, 0.317f, 0.317f), gain, 1e-6f);
    EXPECT_FLOAT_EQ(gainFor(ducking, 0.316f, 0.316f), 1.0f);
}

INSTANTIATE_TEST_SUITE_P(NormalLevelSteps,
        EngineTalkoverLevelTest,
        testing::Values(LevelStep{-6, 0.501187f},
                LevelStep{-12, 0.251189f},
                LevelStep{-18, 0.125893f},
                LevelStep{-24, 0.063096f}));

TEST_F(EngineTalkoverDuckingTest, NormalDetectsNegativePeakWithoutStereoCancellation) {
    EngineTalkoverDucking ducking(config(), kGroup);
    EXPECT_NEAR(gainFor(ducking, 0.4f, -0.4f), 0.125893f, 1e-6f);
    EXPECT_NEAR(gainFor(ducking, -0.4f, 0.0f), 0.125893f, 1e-6f);
}

TEST_F(EngineTalkoverDuckingTest, LevelChangesWhileDuckingAndSurvivesRestart) {
    config()->set(kLevelKey, ConfigValue(-24));
    {
        EngineTalkoverDucking ducking(config(), kGroup);
        EXPECT_NEAR(gainFor(ducking, 0.4f, 0.4f), 0.063096f, 1e-6f);
        // As Preferences > Sound Hardware sets it.
        PollingControlProxy level(kLevelKey);
        level.set(-6);
        EXPECT_NEAR(gainFor(ducking, 0.4f, 0.4f), 0.501187f, 1e-6f);
        EXPECT_EQ(config()->getValue<int>(kLevelKey), -6);
    }
    saveAndReloadConfig();
    EngineTalkoverDucking reopened(config(), kGroup);
    EXPECT_NEAR(gainFor(reopened, 0.4f, 0.4f), 0.501187f, 1e-6f);
}

TEST_F(EngineTalkoverDuckingTest, InvalidSavedLevelUsesDefault) {
    config()->set(kLevelKey, ConfigValue(-15));
    EngineTalkoverDucking ducking(config(), kGroup);
    EXPECT_NEAR(gainFor(ducking, 0.4f, 0.4f), 0.125893f, 1e-6f);
}

TEST_F(EngineTalkoverDuckingTest, DefaultAutoKeepsItsExistingThresholdAndStrength) {
    config()->set(kModeKey, ConfigValue(EngineTalkoverDucking::AUTO));
    EngineTalkoverDucking ducking(config(), kGroup);
    EXPECT_NEAR(gainFor(ducking, 0.2f, 0.2f), 0.9f, 1e-6f);
}

TEST_F(EngineTalkoverDuckingTest, ModeValuesAreAppendOnly) {
    EXPECT_EQ(0, EngineTalkoverDucking::OFF);
    EXPECT_EQ(1, EngineTalkoverDucking::AUTO);
    EXPECT_EQ(2, EngineTalkoverDucking::MANUAL);
    EXPECT_EQ(3, EngineTalkoverDucking::NORMAL);
    EXPECT_EQ(4, EngineTalkoverDucking::ADVANCED);
}

TEST_F(EngineTalkoverDuckingTest, SavedAdvancedModeSurvivesRestart) {
    config()->set(kModeKey, ConfigValue(EngineTalkoverDucking::AUTO));
    {
        EngineTalkoverDucking ducking(config(), kGroup);
        ControlObject::set(ConfigKey(kGroup, QStringLiteral("talkoverDucking")),
                EngineTalkoverDucking::ADVANCED);
        EXPECT_EQ(EngineTalkoverDucking::ADVANCED, ducking.getMode());
    }
    saveAndReloadConfig();
    EngineTalkoverDucking reopened(config(), kGroup);
    EXPECT_EQ(EngineTalkoverDucking::ADVANCED, reopened.getMode());
}

TEST_F(EngineTalkoverDuckingTest, AdvancedCutsMidsNotLows) {
    config()->set(kModeKey, ConfigValue(EngineTalkoverDucking::ADVANCED));
    EngineTalkoverDucking mid(config(), kGroup);
    const double midDb = advancedDb(mid, 1000, 0.5f);
    EXPECT_NEAR(-18.0, midDb, 1.0);
}

TEST_F(EngineTalkoverDuckingTest, AdvancedKeepsMostOfTheLows) {
    config()->set(kModeKey, ConfigValue(EngineTalkoverDucking::ADVANCED));
    EngineTalkoverDucking low(config(), kGroup);
    const double lowDb = advancedDb(low, 40, 0.5f);
    EXPECT_GT(lowDb, -3.0);
}

TEST_F(EngineTalkoverDuckingTest, AdvancedIsBitExactWhenTheMicIsQuiet) {
    config()->set(kModeKey, ConfigValue(EngineTalkoverDucking::ADVANCED));
    EngineTalkoverDucking ducking(config(), kGroup);
    const CSAMPLE key[] = {0.1f, 0.1f};
    std::vector<CSAMPLE> buffer(2048);
    for (std::size_t i = 0; i < buffer.size(); ++i) {
        buffer[i] = static_cast<CSAMPLE>(0.5 * std::sin(i * 0.05));
    }
    const std::vector<CSAMPLE> original = buffer;
    for (int i = 0; i < 4; ++i) {
        ducking.processKey(key, 2, true);
        EXPECT_EQ(1.0f, ducking.getGain(1024));
        ducking.processAdvanced(buffer.data(), buffer.size());
        EXPECT_EQ(original, buffer);
    }
}
} // namespace
// End of AI-generated text.

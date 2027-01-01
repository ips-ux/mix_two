#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <QString>
#include <algorithm>
#include <cmath>
#include <QtDebug>
#include <memory>
#include <tuple>
#include <vector>

#include "control/controlobject.h"
#include "effects/backends/effectsbackendmanager.h"
#include "effects/effectchain.h"
#include "effects/effectslot.h"
#include "effects/effectsmanager.h"
#include "engine/channels/enginechannel.h"
#include "engine/enginelimiter.h"
#include "engine/enginemixer.h"
#include "engine/enginepregain.h"
#include "gtest/gtest.h"
#include "test/signalpathtest.h"
#include "util/math.h"
#include "util/sample.h"
#include "util/types.h"

using ::testing::Return;
using ::testing::_;

namespace {

class EngineChannelMock : public EngineChannel {
  public:
    EngineChannelMock(const QString& group,
            ChannelOrientation defaultOrientation,
            EngineMixer* pEngineMixer)
            : EngineChannel(pEngineMixer->registerChannelGroup(group),
                      defaultOrientation,
                      nullptr,
                      /*isTalkoverChannel*/ false,
                      /*isPrimarydeck*/ true) {
    }

    void applyVolume(CSAMPLE* pBuff, const std::size_t bufferSize) {
        Q_UNUSED(pBuff);
        Q_UNUSED(bufferSize);
    }

    MOCK_METHOD(ActiveState, updateActiveState, (), (override));
    MOCK_METHOD(bool, isActive, (), (override));
    MOCK_METHOD(bool, isMainMixEnabled, (), (override, const));
    MOCK_METHOD(bool, isPflEnabled, (), (override, const));
    MOCK_METHOD(void, process, (CSAMPLE * pInOut, const std::size_t bufferSize), (override));
    MOCK_METHOD(void, collectFeatures, (GroupFeatureState * pGroupFeatures), (override, const));
    MOCK_METHOD(void, postProcess, (const std::size_t bufferSize), (override));
};

class EngineMixerTest
        : public BaseSignalPathTest,
          public testing::WithParamInterface<std::tuple<int, bool>> {
  protected:
    void assertMainBufferMatchesGolden(const QString& testName) {
        assertBufferMatchesReference(m_pEngineMixer->getMainBuffer(),
                QStringLiteral("%1-main").arg(testName));
    };

    void assertHeadphoneBufferMatchesGolden(const QString& testName) {
        assertBufferMatchesReference(m_pEngineMixer->getHeadphoneBuffer(),
                QStringLiteral("%1-headphone").arg(testName));
    };
    void assertBuffers() {
        QString testname = QString(::testing::UnitTest::GetInstance()->current_test_info()->name());
        assertMainBufferMatchesGolden(testname);
        assertHeadphoneBufferMatchesGolden(testname);
    }

    // this contains all the ugliness...
    std::pair<EngineChannelMock*, std::span<const CSAMPLE>> makeChannel(
            const QString& group, float bufferInitValue) {
        auto pChannelOwner = std::make_unique<EngineChannelMock>(
                group, EngineChannel::CENTER, m_pEngineMixer.get());
        auto* pChannel = pChannelOwner.get();
        m_pEngineMixer->addChannel(std::move(pChannelOwner));

        // Pretend that the channel processed the buffer by filling it with values
        auto buffer = m_pEngineMixer->getChannelBuffer(group);
        SampleUtil::fill(const_cast<CSAMPLE*>(buffer.data()), bufferInitValue, buffer.size());
        return {pChannel, buffer};
    }

  public:
    static std::string nameGenerator(
            const testing::TestParamInfo<EngineMixerTest::ParamType>& info) {
        auto [channelCount, isPfl] = info.param;
        std::string name;
        switch (channelCount) {
        case 1:
            name = "Single";
            break;
        case 2:
            name = "Two";
            break;
        case 3:
            name = "Three";
            break;
        }
        name += "Channel";
        if (isPfl) {
            name += "PFL";
        }
        return name;
    };
};

INSTANTIATE_TEST_SUITE_P(EngineMixerTestSuite,
        EngineMixerTest,
        testing::Combine(testing::Values(1, 2, 3), testing::Bool()),
        EngineMixerTest::nameGenerator);

TEST_P(EngineMixerTest, OutputWorks) {
    const auto [channelCount, isPfl] = GetParam();

    std::vector<std::pair<EngineChannelMock*, std::span<const CSAMPLE>>> channels;
    channels.reserve(channelCount);
    for (int i = 1; i <= channelCount; ++i) {
        QString group = QStringLiteral("[Test%1]").arg(i);
        CSAMPLE bufferInitValue = i * 0.1f;
        channels.push_back(makeChannel(group, bufferInitValue));
    }

    for (auto [pChannel, buffer] : channels) {
        // Instruct the mock to claim it is active and main
        EXPECT_CALL(*pChannel, updateActiveState())
                .Times(1)
                .WillOnce(Return(EngineChannel::ActiveState::Active));
        // behavior needs to differ slightly depending on whether channel is PFL
        if (isPfl) {
            EXPECT_CALL(*pChannel, isActive())
                    .Times(2)
                    .WillRepeatedly(Return(true));
        } else {
            EXPECT_CALL(*pChannel, isActive())
                    .Times(1)
                    .WillOnce(Return(true));
        }
        EXPECT_CALL(*pChannel, isMainMixEnabled())
                .Times(1)
                .WillOnce(Return(true));
        EXPECT_CALL(*pChannel, isPflEnabled())
                .Times(1)
                .WillOnce(Return(isPfl));
        EXPECT_CALL(*pChannel, collectFeatures(_))
                .Times(1);
        EXPECT_CALL(*pChannel, postProcess(static_cast<int>(buffer.size())))
                .Times(1);

        // Instruct the mock to just return when process() gets called.
        EXPECT_CALL(*pChannel, process(_, static_cast<int>(buffer.size())))
                .Times(1)
                .WillOnce(Return());
    }

    m_pEngineMixer->process(static_cast<int>(channels.at(0).second.size()));

    assertBuffers();
}

// Mix Two: MASTER CUE ([Master],main_cue) puts the main mix in the
// headphones even with MIXING (headMix) turned fully to CUE.
class EngineMixerMainCueTest : public EngineMixerTest {
  protected:
    void processOneMainChannel() {
        auto [pChannel, buffer] = makeChannel(QStringLiteral("[Test1]"), 0.5f);
        EXPECT_CALL(*pChannel, updateActiveState())
                .WillRepeatedly(Return(EngineChannel::ActiveState::Active));
        EXPECT_CALL(*pChannel, isActive()).WillRepeatedly(Return(true));
        EXPECT_CALL(*pChannel, isMainMixEnabled()).WillRepeatedly(Return(true));
        EXPECT_CALL(*pChannel, isPflEnabled()).WillRepeatedly(Return(false));
        EXPECT_CALL(*pChannel, collectFeatures(_)).Times(testing::AnyNumber());
        EXPECT_CALL(*pChannel, postProcess(_)).Times(testing::AnyNumber());
        EXPECT_CALL(*pChannel, process(_, _)).WillRepeatedly(Return());
        // Twice, so the headphone gain ramps have settled.
        m_pEngineMixer->process(static_cast<int>(buffer.size()));
        m_pEngineMixer->process(static_cast<int>(buffer.size()));
        m_bufferSize = buffer.size();
    }

    double headphoneLevel() const {
        double sum = 0;
        for (CSAMPLE v : m_pEngineMixer->getHeadphoneBuffer().subspan(0, m_bufferSize)) {
            sum += std::fabs(v);
        }
        return sum / m_bufferSize;
    }

    double mainLevel() const {
        double sum = 0;
        for (CSAMPLE v : m_pEngineMixer->getMainBuffer().subspan(0, m_bufferSize)) {
            sum += std::fabs(v);
        }
        return sum / m_bufferSize;
    }

    std::size_t m_bufferSize = 0;
};

TEST_F(EngineMixerMainCueTest, MainCueSendsTheMainMixToTheHeadphones) {
    ControlObject::set(ConfigKey(QStringLiteral("[Master]"), QStringLiteral("headMix")), -1.0);
    ControlObject::set(ConfigKey(QStringLiteral("[Master]"), QStringLiteral("main_cue")), 1.0);
    processOneMainChannel();
    ASSERT_GT(mainLevel(), 0.0);
    EXPECT_NEAR(mainLevel(), headphoneLevel(), 1e-4);
}

TEST_F(EngineMixerMainCueTest, WithoutMainCueTheCueSideIsSilent) {
    ControlObject::set(ConfigKey(QStringLiteral("[Master]"), QStringLiteral("headMix")), -1.0);
    ControlObject::set(ConfigKey(QStringLiteral("[Master]"), QStringLiteral("main_cue")), 0.0);
    processOneMainChannel();
    ASSERT_GT(mainLevel(), 0.0);
    EXPECT_NEAR(0.0, headphoneLevel(), 1e-6);
}

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: an effect unit that is on for a channel is not heard on the CUE
// (headphone) signal of that channel, as on a Pioneer mixer. It is heard on
// the main mix.
class EngineMixerCueEffectTest : public EngineMixerMainCueTest {
  protected:
    const QString m_group = QStringLiteral("[Test1]");
    const QString m_unit = QStringLiteral("[EffectRack1_EffectUnit1]");
    const QString m_slot = QStringLiteral("[EffectRack1_EffectUnit1_Effect1]");

    // One PFL channel with a constant level, and a bitcrusher in effect unit 1.
    void setUpPflChannelAndEffect() {
        m_pEffectsManager->registerInputChannel(
                m_pEngineMixer->registerChannelGroup(m_group));
        m_pEffectsManager->setup();

        auto pManifest = m_pEffectsManager->getBackendManager()->getManifest(
                QStringLiteral("org.mixxx.effects.bitcrusher"),
                EffectBackendType::BuiltIn);
        ASSERT_TRUE(pManifest);
        m_pEffectsManager->getStandardEffectChain(0)->getEffectSlot(0)->loadEffectWithDefaults(
                pManifest);
        ControlObject::set(ConfigKey(m_unit, QStringLiteral("mix")), 1.0);
        ControlObject::set(ConfigKey(m_unit, QStringLiteral("enabled")), 1.0);
        ControlObject::set(ConfigKey(m_slot, QStringLiteral("enabled")), 1.0);
        // The lowest bit depth: a constant level comes out as another level.
        ControlObject::set(ConfigKey(m_slot, QStringLiteral("meta")), 1.0);
        ControlObject::set(ConfigKey(QStringLiteral("[Master]"), QStringLiteral("headMix")), -1.0);
        ControlObject::set(ConfigKey(QStringLiteral("[Master]"), QStringLiteral("main_cue")), 0.0);

        auto [pChannel, buffer] = makeChannel(m_group, 0.3f);
        EXPECT_CALL(*pChannel, updateActiveState())
                .WillRepeatedly(Return(EngineChannel::ActiveState::Active));
        EXPECT_CALL(*pChannel, isActive()).WillRepeatedly(Return(true));
        EXPECT_CALL(*pChannel, isMainMixEnabled()).WillRepeatedly(Return(true));
        EXPECT_CALL(*pChannel, isPflEnabled()).WillRepeatedly(Return(true));
        EXPECT_CALL(*pChannel, collectFeatures(_)).Times(testing::AnyNumber());
        EXPECT_CALL(*pChannel, postProcess(_)).Times(testing::AnyNumber());
        // The channel gives the same level in each callback. The main mix
        // changes the channel buffer in place, so fill it again each time.
        EXPECT_CALL(*pChannel, process(_, _))
                .WillRepeatedly([](CSAMPLE* pInOut, const std::size_t bufferSize) {
                    SampleUtil::fill(pInOut, 0.3f, bufferSize);
                });
        m_bufferSize = buffer.size();
    }

    // Several buffers, so the gain ramps and the effect fades have settled.
    void processSomeBuffers() {
        for (int i = 0; i < 6; ++i) {
            m_pEngineMixer->process(static_cast<int>(m_bufferSize));
        }
    }

    std::vector<CSAMPLE> copyOf(std::span<const CSAMPLE> buffer) const {
        const auto used = buffer.subspan(0, m_bufferSize);
        return std::vector<CSAMPLE>(used.begin(), used.end());
    }

    // Mean distance, sample by sample, of a buffer from an earlier copy. The
    // mean level alone does not show the bitcrusher.
    double distance(std::span<const CSAMPLE> buffer, const std::vector<CSAMPLE>& reference) const {
        double sum = 0;
        for (std::size_t i = 0; i < reference.size(); ++i) {
            sum += std::fabs(buffer[i] - reference[i]);
        }
        return sum / reference.size();
    }

    void setEffectForChannel(bool on) {
        ControlObject::set(ConfigKey(m_unit, QStringLiteral("group_[Test1]_enable")),
                on ? 1.0 : 0.0);
    }
};

TEST_F(EngineMixerCueEffectTest, ChannelEffectIsNotHeardOnCue) {
    setUpPflChannelAndEffect();
    setEffectForChannel(false);
    processSomeBuffers();
    ASSERT_GT(mainLevel(), 0.01);
    ASSERT_GT(headphoneLevel(), 0.01);
    const std::vector<CSAMPLE> dryMain = copyOf(m_pEngineMixer->getMainBuffer());
    const std::vector<CSAMPLE> dryCue = copyOf(m_pEngineMixer->getHeadphoneBuffer());

    setEffectForChannel(true);
    processSomeBuffers();
    // The effect is heard on the main mix.
    EXPECT_GT(distance(m_pEngineMixer->getMainBuffer(), dryMain), 0.01);
    // The CUE signal stays dry.
    EXPECT_LT(distance(m_pEngineMixer->getHeadphoneBuffer(), dryCue), 1e-4);
}

TEST_F(EngineMixerCueEffectTest, EffectUnitOnTheHeadphonesIsHeardOnCue) {
    setUpPflChannelAndEffect();
    setEffectForChannel(false);
    processSomeBuffers();
    ASSERT_GT(headphoneLevel(), 0.01);
    const std::vector<CSAMPLE> dryMain = copyOf(m_pEngineMixer->getMainBuffer());
    const std::vector<CSAMPLE> dryCue = copyOf(m_pEngineMixer->getHeadphoneBuffer());

    // The unit is on for the headphone output, not for the channel.
    ControlObject::set(ConfigKey(m_unit, QStringLiteral("group_[Headphone]_enable")), 1.0);
    processSomeBuffers();
    EXPECT_GT(distance(m_pEngineMixer->getHeadphoneBuffer(), dryCue), 0.01);
    EXPECT_LT(distance(m_pEngineMixer->getMainBuffer(), dryMain), 1e-4);
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the peak limiter of the main and booth outputs, and Output Level.
// This mixer has the record / broadcast mix (sidechain) switched on.
class EngineMixerLimiterTest : public MixxxTest {
  protected:
    void SetUp() override {
        config()->setValue(kOutputLevelKey, -12);
        m_pNumDecks = std::make_unique<ControlObject>(
                ConfigKey(QStringLiteral("[App]"), QStringLiteral("num_decks")));
        m_pNumSamplers = std::make_unique<ControlObject>(
                ConfigKey(QStringLiteral("[App]"), QStringLiteral("num_samplers")));
        m_pNumPreviewDecks = std::make_unique<ControlObject>(
                ConfigKey(QStringLiteral("[App]"), QStringLiteral("num_preview_decks")));
        m_pChannelHandleFactory = std::make_shared<ChannelHandleFactory>();
        m_pEffectsManager = std::make_unique<EffectsManager>(config(), m_pChannelHandleFactory);
        m_pEngineMixer = std::make_unique<TestEngineMixer>(config(),
                QStringLiteral("[Master]"),
                m_pEffectsManager.get(),
                m_pChannelHandleFactory,
                true);
    }

    void TearDown() override {
        m_pEngineMixer.reset();
        m_pEffectsManager.reset();
    }

    void processChannelAtLevel(CSAMPLE level, bool pfl = false, double faderPosition = 1.0) {
        const QString group = QStringLiteral("[Test1]");
        auto pOwner = std::make_unique<EngineChannelMock>(
                group, EngineChannel::CENTER, m_pEngineMixer.get());
        auto* pChannel = pOwner.get();
        m_pEngineMixer->addChannel(std::move(pOwner));
        EXPECT_CALL(*pChannel, updateActiveState())
                .WillRepeatedly(Return(EngineChannel::ActiveState::Active));
        EXPECT_CALL(*pChannel, isActive()).WillRepeatedly(Return(true));
        EXPECT_CALL(*pChannel, isMainMixEnabled()).WillRepeatedly(Return(true));
        EXPECT_CALL(*pChannel, isPflEnabled()).WillRepeatedly(Return(pfl));
        EXPECT_CALL(*pChannel, collectFeatures(_)).Times(testing::AnyNumber());
        EXPECT_CALL(*pChannel, postProcess(_)).Times(testing::AnyNumber());
        EXPECT_CALL(*pChannel, process(_, _))
                .WillRepeatedly([level](CSAMPLE* pInOut, const std::size_t bufferSize) {
                    SampleUtil::fill(pInOut, level, bufferSize);
                });
        ControlObject::getControl(ConfigKey(group, QStringLiteral("volume")))
                ->setParameter(faderPosition);
        m_bufferSize = m_pEngineMixer->getChannelBuffer(group).size();
        // Several buffers, so the gain ramps have settled.
        for (int i = 0; i < 4; ++i) {
            m_pEngineMixer->process(m_bufferSize);
        }
    }

    CSAMPLE peakOf(std::span<const CSAMPLE> buffer) const {
        CSAMPLE peak = 0;
        for (CSAMPLE v : buffer.subspan(0, m_bufferSize)) {
            peak = std::max(peak, std::fabs(v));
        }
        return peak;
    }

    const ConfigKey kOutputLevelKey{QStringLiteral("[App]"), QStringLiteral("output_level")};
    std::unique_ptr<ControlObject> m_pNumDecks;
    std::unique_ptr<ControlObject> m_pNumSamplers;
    std::unique_ptr<ControlObject> m_pNumPreviewDecks;
    ChannelHandleFactoryPointer m_pChannelHandleFactory;
    std::unique_ptr<EffectsManager> m_pEffectsManager;
    std::unique_ptr<TestEngineMixer> m_pEngineMixer;
    std::size_t m_bufferSize = 0;
};

TEST_F(EngineMixerLimiterTest, LoudMainAndBoothStayUnderTheCeiling) {
    ControlObject::set(ConfigKey(QStringLiteral("[Master]"), QStringLiteral("gain")), 4.0);
    ControlObject::set(ConfigKey(QStringLiteral("[Master]"), QStringLiteral("booth_gain")), 4.0);
    processChannelAtLevel(0.5f);
    EXPECT_LE(peakOf(m_pEngineMixer->getMainBuffer()), EngineLimiter::kCeiling * 1.000001f);
    EXPECT_GT(peakOf(m_pEngineMixer->getMainBuffer()), EngineLimiter::kCeiling * 0.9f);
    EXPECT_LE(peakOf(m_pEngineMixer->getBoothBuffer()), EngineLimiter::kCeiling * 1.000001f);
    EXPECT_GT(peakOf(m_pEngineMixer->getBoothBuffer()), EngineLimiter::kCeiling * 0.9f);
}

TEST_F(EngineMixerLimiterTest, RecordMixIsNotLimited) {
    ControlObject::set(ConfigKey(QStringLiteral("[Master]"), QStringLiteral("gain")), 4.0);
    processChannelAtLevel(0.5f);
    EXPECT_NEAR(2.0, peakOf(m_pEngineMixer->getSidechainBuffer()), 1e-3);
}

TEST_F(EngineMixerLimiterTest, BelowTheCeilingTheMainIsBitExact) {
    processChannelAtLevel(0.5f);
    const auto main = m_pEngineMixer->getMainBuffer().subspan(0, m_bufferSize);
    const auto record = m_pEngineMixer->getSidechainBuffer().subspan(0, m_bufferSize);
    ASSERT_GT(peakOf(main), 0.1f);
    EXPECT_TRUE(std::equal(main.begin(), main.end(), record.begin()));
}

TEST_F(EngineMixerLimiterTest, SavedOutputLevelIsLoaded) {
    EXPECT_DOUBLE_EQ(-12.0, ControlObject::get(kOutputLevelKey));
}

TEST(EnginePregainOutputLevelTest, LevelTable) {
    EXPECT_EQ(1.0f, EnginePregain::outputLevelGain(0));
    EXPECT_FLOAT_EQ(static_cast<float>(db2ratio(-3.0)), EnginePregain::outputLevelGain(-3));
    EXPECT_FLOAT_EQ(static_cast<float>(db2ratio(-9.0)), EnginePregain::outputLevelGain(-9));
    EXPECT_FLOAT_EQ(static_cast<float>(db2ratio(-21.0)), EnginePregain::outputLevelGain(-21));
    // Any other value is NONE.
    for (const double invalid : {-24.0, -15.5, -1.0, 3.0, 9.0}) {
        EXPECT_EQ(1.0f, EnginePregain::outputLevelGain(invalid)) << invalid;
    }
}

class EnginePregainDeckTest : public MixxxTest {
  protected:
    CSAMPLE levelAfterTwoBuffers(double outputLevelDb) {
        ControlObject outputLevel(
                ConfigKey(QStringLiteral("[App]"), QStringLiteral("output_level")));
        outputLevel.set(outputLevelDb);
        ControlObject passthrough(
                ConfigKey(QStringLiteral("[TestDeck]"), QStringLiteral("passthrough")));
        EnginePregain pregain(QStringLiteral("[TestDeck]"));
        pregain.setSpeedAndScratching(1.0, false);
        pregain.setSpeedAndScratching(1.0, false);
        std::vector<CSAMPLE> buffer(512);
        for (int i = 0; i < 2; ++i) {
            std::fill(buffer.begin(), buffer.end(), 0.5f);
            pregain.process(buffer.data(), buffer.size());
        }
        return buffer.back();
    }
};

TEST_F(EnginePregainDeckTest, NoneKeepsTheLevel) {
    EXPECT_FLOAT_EQ(0.5f, levelAfterTwoBuffers(0));
}

TEST_F(EnginePregainDeckTest, Minus9LowersTheDeck) {
    EXPECT_NEAR(ratio2db(levelAfterTwoBuffers(-9) / 0.5), -9.0, 0.01);
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the Channel Fader Curve, [App],channel_fader_curve.
const ConfigKey kFaderCurveKey{QStringLiteral("[App]"), QStringLiteral("channel_fader_curve")};

CSAMPLE meanOf(std::span<const CSAMPLE> buffer) {
    double sum = 0;
    for (CSAMPLE v : buffer) {
        sum += v;
    }
    return static_cast<CSAMPLE>(sum / buffer.size());
}

TEST(EngineMixerChannelFaderCurveTest, CurveTable) {
    // Curve 1: rises at the back.
    EXPECT_FLOAT_EQ(0.015625f, EngineMixer::channelFaderCurveGain(0.25, 1));
    EXPECT_FLOAT_EQ(0.125f, EngineMixer::channelFaderCurveGain(0.5, 1));
    EXPECT_FLOAT_EQ(0.421875f, EngineMixer::channelFaderCurveGain(0.75, 1));
    // Curve 2: gradual.
    EXPECT_FLOAT_EQ(0.25f, EngineMixer::channelFaderCurveGain(0.25, 2));
    EXPECT_FLOAT_EQ(0.5f, EngineMixer::channelFaderCurveGain(0.5, 2));
    EXPECT_FLOAT_EQ(0.75f, EngineMixer::channelFaderCurveGain(0.75, 2));
    // Curve 3: rises in front.
    EXPECT_FLOAT_EQ(0.578125f, EngineMixer::channelFaderCurveGain(0.25, 3));
    EXPECT_FLOAT_EQ(0.875f, EngineMixer::channelFaderCurveGain(0.5, 3));
    EXPECT_FLOAT_EQ(0.984375f, EngineMixer::channelFaderCurveGain(0.75, 3));
}

TEST(EngineMixerChannelFaderCurveTest, EndsAreSilentAndUnity) {
    for (int curve = 1; curve <= 3; ++curve) {
        EXPECT_EQ(0.0f, EngineMixer::channelFaderCurveGain(0.0, curve)) << curve;
        EXPECT_EQ(1.0f, EngineMixer::channelFaderCurveGain(1.0, curve)) << curve;
    }
}

TEST(EngineMixerChannelFaderCurveTest, InvalidSavedCurveIsTheMixxxCurve) {
    EXPECT_EQ(0, EngineMixer::validChannelFaderCurve(0));
    EXPECT_EQ(3, EngineMixer::validChannelFaderCurve(3));
    for (const double invalid : {-1.0, 4.0, 1.5, std::nan("")}) {
        EXPECT_EQ(0, EngineMixer::validChannelFaderCurve(invalid)) << invalid;
    }
}

TEST_F(EngineMixerLimiterTest, MixxxCurveKeepsTodaysGain) {
    // Default 0: the gain is the value of the volume control.
    EXPECT_DOUBLE_EQ(0.0, ControlObject::get(kFaderCurveKey));
    processChannelAtLevel(0.5f, false, 0.5);
    const double volume = ControlObject::get(ConfigKey(QStringLiteral("[Test1]"), QStringLiteral("volume")));
    ASSERT_LT(volume, 0.5);
    EXPECT_NEAR(0.5 * volume, meanOf(m_pEngineMixer->getMainBuffer().subspan(0, m_bufferSize)), 1e-6);
}

TEST_F(EngineMixerLimiterTest, GradualCurveSetsTheMainGain) {
    ControlObject::set(kFaderCurveKey, 2);
    processChannelAtLevel(0.5f, false, 0.5);
    EXPECT_NEAR(0.25, meanOf(m_pEngineMixer->getMainBuffer().subspan(0, m_bufferSize)), 1e-6);
    ControlObject::set(kFaderCurveKey, 1);
    for (int i = 0; i < 4; ++i) {
        m_pEngineMixer->process(m_bufferSize);
    }
    EXPECT_NEAR(0.0625, meanOf(m_pEngineMixer->getMainBuffer().subspan(0, m_bufferSize)), 1e-6);
}

TEST_F(EngineMixerLimiterTest, CurveDoesNotChangeTheCue) {
    ControlObject::set(ConfigKey(QStringLiteral("[Master]"), QStringLiteral("headMix")), -1.0);
    ControlObject::set(kFaderCurveKey, 0);
    processChannelAtLevel(0.5f, true, 0.5);
    const CSAMPLE cueMixxx = meanOf(m_pEngineMixer->getHeadphoneBuffer().subspan(0, m_bufferSize));
    ASSERT_GT(cueMixxx, 0.01f);
    ControlObject::set(kFaderCurveKey, 1);
    for (int i = 0; i < 4; ++i) {
        m_pEngineMixer->process(m_bufferSize);
    }
    EXPECT_FLOAT_EQ(cueMixxx, meanOf(m_pEngineMixer->getHeadphoneBuffer().subspan(0, m_bufferSize)));
}

class EngineMixerSavedCurveTest : public EngineMixerLimiterTest {
  protected:
    void SetUp() override {
        config()->setValue(kFaderCurveKey, 3);
        EngineMixerLimiterTest::SetUp();
    }
};

TEST_F(EngineMixerSavedCurveTest, SavedCurveIsLoaded) {
    EXPECT_DOUBLE_EQ(3.0, ControlObject::get(kFaderCurveKey));
    processChannelAtLevel(0.5f, false, 0.5);
    EXPECT_NEAR(0.4375, meanOf(m_pEngineMixer->getMainBuffer().subspan(0, m_bufferSize)), 1e-6);
}
// End of AI-generated text.

} // namespace

// AI-generated (Claude Code). Start of AI-generated text.
// Tests for the sampler pad: Gate mode (the slot plays only while the pad is
// held) and the bank rule (a slot that starts stops the slot at the same pad
// position of the other banks), as rekordbox does.

#include <gtest/gtest.h>

#include <thread>

#include "control/controlproxy.h"
#include "mixer/sampler.h"
#include "test/signalpathtest.h"

namespace {

const QString kSampler1 = QStringLiteral("[Sampler1]");
const QString kSampler2 = QStringLiteral("[Sampler2]");
const QString kSampler17 = QStringLiteral("[Sampler17]");

class SamplerPadTest : public BaseSignalPathTest {
  protected:
    void SetUp() override {
        BaseSignalPathTest::SetUp();
        m_pSampler1 = makeSampler(kSampler1);
        m_pSampler2 = makeSampler(kSampler2);
        m_pSampler17 = makeSampler(kSampler17);
        const QString location = getTestDir().filePath(QStringLiteral("sine-30.wav"));
        for (Sampler* pSampler : {m_pSampler1.get(), m_pSampler2.get(), m_pSampler17.get()}) {
            TrackPointer pTrack = Track::newTemporary(
                    mixxx::FileAccess(mixxx::FileInfo(location)));
            loadSamplerTrack(pSampler, pTrack);
        }
        ProcessBuffer();
    }

    // As BaseSignalPathTest::loadTrack(), for a sampler.
    void loadSamplerTrack(Sampler* pSampler, TrackPointer pTrack) {
        EngineDeck* pEngineDeck = pSampler->getEngineDeck();
        pSampler->slotLoadTrack(pTrack,
#ifdef __STEM__
                mixxx::StemChannelSelection(),
#endif
                false);
        ProcessBuffer();
        for (int i = 0; i < 2000; ++i) {
            if (pEngineDeck->getEngineBuffer()->isTrackLoaded()) {
                break;
            }
            QTest::qSleep(1);
        }
        ASSERT_TRUE(pEngineDeck->getEngineBuffer()->isTrackLoaded());
    }

    void TearDown() override {
        m_pSampler17.reset();
        m_pSampler2.reset();
        m_pSampler1.reset();
        BaseSignalPathTest::TearDown();
    }

    std::unique_ptr<Sampler> makeSampler(const QString& group) {
        return std::make_unique<Sampler>(nullptr,
                m_pConfig,
                m_pEngineMixer.get(),
                m_pEffectsManager.get(),
                EngineChannel::CENTER,
                m_pEngineMixer->registerChannelGroup(group));
    }

    static double get(const QString& group, const char* item) {
        return ControlObject::get(ConfigKey(group, QString::fromLatin1(item)));
    }

    static void set(const QString& group, const char* item, double value) {
        ControlObject::set(ConfigKey(group, QString::fromLatin1(item)), value);
    }

    static void push(const QString& group, const char* item) {
        set(group, item, 1.0);
        set(group, item, 0.0);
    }

    std::unique_ptr<Sampler> m_pSampler1;
    std::unique_ptr<Sampler> m_pSampler2;
    std::unique_ptr<Sampler> m_pSampler17;
};

TEST_F(SamplerPadTest, ControlsExist) {
    EXPECT_TRUE(ControlObject::exists(ConfigKey(kSampler1, QStringLiteral("sampler_gate"))));
    EXPECT_TRUE(ControlObject::exists(ConfigKey(kSampler1, QStringLiteral("sampler_pad"))));
    EXPECT_DOUBLE_EQ(0.0, get(kSampler1, "sampler_gate"));
}

// A controller pushes the pad in its own thread. The main thread does not run
// its event loop here, as when the screen is busy.
TEST_F(SamplerPadTest, PadActsInTheThreadOfThePush) {
    set(kSampler1, "sampler_gate", 1.0);
    std::thread([] { set(kSampler1, "sampler_pad", 1.0); }).join();
    EXPECT_DOUBLE_EQ(1.0, get(kSampler1, "play"));
    ProcessBuffer();
    std::thread([] { set(kSampler1, "sampler_pad", 0.0); }).join();
    EXPECT_DOUBLE_EQ(0.0, get(kSampler1, "play"));
}

TEST_F(SamplerPadTest, PadPlaysFromStart) {
    ASSERT_TRUE(ControlObject::exists(ConfigKey(kSampler1, QStringLiteral("sampler_pad"))));
    set(kSampler1, "sampler_pad", 1.0);
    ProcessBuffer();
    EXPECT_DOUBLE_EQ(1.0, get(kSampler1, "play"));
    set(kSampler1, "sampler_pad", 0.0);
    ProcessBuffer();
    // Without Gate the slot plays on after the release.
    EXPECT_DOUBLE_EQ(1.0, get(kSampler1, "play"));
}

TEST_F(SamplerPadTest, GateReleaseStops) {
    ASSERT_TRUE(ControlObject::exists(ConfigKey(kSampler1, QStringLiteral("sampler_gate"))));
    set(kSampler1, "sampler_gate", 1.0);
    set(kSampler1, "sampler_pad", 1.0);
    for (int i = 0; i < 10; ++i) {
        ProcessBuffer();
    }
    EXPECT_DOUBLE_EQ(1.0, get(kSampler1, "play"));
    EXPECT_GT(get(kSampler1, "playposition"), 0.0);
    set(kSampler1, "sampler_pad", 0.0);
    ProcessBuffer();
    EXPECT_DOUBLE_EQ(0.0, get(kSampler1, "play"));
    // Back at the start point for the next push.
    EXPECT_NEAR(0.0, get(kSampler1, "playposition"), 0.001);
}

TEST_F(SamplerPadTest, GateValueIsPerSlot) {
    ASSERT_TRUE(ControlObject::exists(ConfigKey(kSampler1, QStringLiteral("sampler_gate"))));
    set(kSampler1, "sampler_gate", 1.0);
    EXPECT_DOUBLE_EQ(0.0, get(kSampler2, "sampler_gate"));
}

TEST_F(SamplerPadTest, GateValueIsLoadedFromSettings) {
    const QString kSampler3 = QStringLiteral("[Sampler3]");
    config()->setValue(ConfigKey(kSampler3, QStringLiteral("sampler_gate")), 1);
    std::unique_ptr<Sampler> pSampler3 = makeSampler(kSampler3);
    EXPECT_DOUBLE_EQ(1.0, get(kSampler3, "sampler_gate"));
    pSampler3.reset();
}

TEST_F(SamplerPadTest, SamePositionOtherBankStops) {
    push(kSampler1, "cue_gotoandplay");
    ProcessBuffer();
    ASSERT_DOUBLE_EQ(1.0, get(kSampler1, "play"));
    // Slot 17 is pad 1 of bank 2.
    push(kSampler17, "cue_gotoandplay");
    ProcessBuffer();
    EXPECT_DOUBLE_EQ(1.0, get(kSampler17, "play"));
    EXPECT_DOUBLE_EQ(0.0, get(kSampler1, "play"));
    // And back.
    push(kSampler1, "cue_gotoandplay");
    ProcessBuffer();
    EXPECT_DOUBLE_EQ(1.0, get(kSampler1, "play"));
    EXPECT_DOUBLE_EQ(0.0, get(kSampler17, "play"));
}

TEST_F(SamplerPadTest, OtherPositionKeepsPlaying) {
    push(kSampler2, "cue_gotoandplay");
    ProcessBuffer();
    push(kSampler17, "cue_gotoandplay");
    ProcessBuffer();
    EXPECT_DOUBLE_EQ(1.0, get(kSampler2, "play"));
    EXPECT_DOUBLE_EQ(1.0, get(kSampler17, "play"));
}

} // namespace
// End of AI-generated text.

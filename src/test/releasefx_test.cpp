// AI-generated (Claude Code). Start of AI-generated text.
// Tests of the Mix Two RELEASE FX: the per-deck host (PadFxHostEffect) and
// the main-thread rules (PadFxManager, through EffectsManager).
#include <gtest/gtest.h>

#include <QCoreApplication>
#include <cmath>
#include <iostream>
#include <memory>
#include <vector>

#include "control/controlobject.h"
#include "effects/backends/builtin/padfxhosteffect.h"
#include "effects/effectsmanager.h"
#include "engine/channelhandle.h"
#include "engine/effects/groupfeaturestate.h"
#include "test/mixxxtest.h"
#include "util/samplebuffer.h"

namespace {

const QString kDeck = QStringLiteral("[Channel1]");
constexpr int kFrames = 256;
constexpr int kBeatFrames = 480; // one beat of 0.01 s at 48 kHz

class ReleaseFxHostTest : public MixxxTest {
  protected:
    void SetUp() override {
        m_pRelease = std::make_unique<ControlObject>(
                ConfigKey(PadFxHostEffect::deckGroup(kDeck), QStringLiteral("release")));
        m_pBeat = std::make_unique<ControlObject>(
                ConfigKey(QStringLiteral("[ReleaseFX]"), QStringLiteral("beat")));
        m_pBeat->set(4); // one beat
        m_deck = m_factory.getOrCreateHandle(kDeck);
        m_main = m_factory.getOrCreateHandle(QStringLiteral("[Master]"));
        m_headphone = m_factory.getOrCreateHandle(QStringLiteral("[Headphone]"));
        const QSet<ChannelHandleAndGroup> inputs = {ChannelHandleAndGroup(m_deck, kDeck)};
        const QSet<ChannelHandleAndGroup> outputs = {
                ChannelHandleAndGroup(m_main, QStringLiteral("[Master]")),
                ChannelHandleAndGroup(m_headphone, QStringLiteral("[Headphone]"))};
        m_host.initialize(inputs, outputs, m_parameters);
        m_features.beat_length = GroupFeatureBeatLength{0.01, 1.0};
    }

    void run(const std::function<float(int)>& signal) {
        mixxx::SampleBuffer in(kFrames * 2);
        mixxx::SampleBuffer out(kFrames * 2);
        for (int f = 0; f < kFrames; ++f) {
            in[f * 2] = in[f * 2 + 1] = signal(m_frame + f);
        }
        m_host.process(m_deck,
                m_main,
                in.data(),
                out.data(),
                m_parameters,
                EffectEnableState::Enabled,
                m_features);
        for (int i = 0; i < kFrames * 2; ++i) {
            m_in.push_back(in[i]);
            m_out.push_back(out[i]);
        }
        m_frame += kFrames;
    }
    void runSilence(int buffers) {
        for (int b = 0; b < buffers; ++b) {
            run([](int) { return 0.0f; });
        }
    }
    float left(int frame) const {
        return m_out[frame * 2];
    }

    ChannelHandleFactory m_factory;
    ChannelHandle m_deck;
    ChannelHandle m_main;
    ChannelHandle m_headphone;
    mixxx::EngineParameters m_parameters{mixxx::audio::SampleRate(48000), kFrames};
    GroupFeatureState m_features;
    PadFxHostEffect m_host;
    std::unique_ptr<ControlObject> m_pRelease;
    std::unique_ptr<ControlObject> m_pBeat;
    std::vector<float> m_in;
    std::vector<float> m_out;
    int m_frame = 0;
};

std::function<float(int)> sine(double hz, double amplitude) {
    return [hz, amplitude](int frame) {
        return static_cast<float>(amplitude * std::sin(2.0 * M_PI * hz * frame / 48000));
    };
}

TEST_F(ReleaseFxHostTest, IdleIsBitExact) {
    for (int b = 0; b < 10; ++b) {
        run(sine(700, 1.5));
    }
    for (std::size_t i = 0; i < m_out.size(); ++i) {
        ASSERT_EQ(m_in[i], m_out[i]) << "sample " << i;
    }
}

TEST_F(ReleaseFxHostTest, EchoRepeatsTheLastBeatAndFades) {
    runSilence(4);
    run([](int frame) { return frame == 4 * kFrames + 16 ? 1.0f : 0.0f; });
    const int press = m_frame; // the impulse is 240 frames before it
    m_pRelease->set(1);
    runSilence(10);
    EXPECT_NEAR(0.6f, left(press + 240), 1e-4);
    EXPECT_NEAR(0.36f, left(press + 240 + kBeatFrames), 1e-4);
    EXPECT_NEAR(0.0f, left(press + 100), 1e-6);
}

TEST_F(ReleaseFxHostTest, EchoTailContinuesAfterRelease) {
    runSilence(4);
    run([](int frame) { return frame == 4 * kFrames + 16 ? 1.0f : 0.0f; });
    const int press = m_frame;
    m_pRelease->set(1);
    runSilence(3);
    m_pRelease->set(0); // the sound returns; the repeats ring out
    runSilence(10);
    EXPECT_NEAR(0.216f, left(press + 240 + 2 * kBeatFrames), 1e-4);
    EXPECT_NEAR(0.1296f, left(press + 240 + 3 * kBeatFrames), 1e-4);
}

TEST_F(ReleaseFxHostTest, VinylBrakeStopsInTheBeatAndTheReleaseReturnsTheSound) {
    for (int b = 0; b < 8; ++b) {
        run(sine(1000, 0.5));
    }
    const int press = m_frame;
    m_pRelease->set(2);
    for (int b = 0; b < 6; ++b) {
        run(sine(1000, 0.5));
    }
    for (int f = press + kBeatFrames + 100; f < press + 6 * kFrames; ++f) {
        ASSERT_LT(std::abs(left(f)), 0.01f) << "frame " << f - press;
    }
    m_pRelease->set(0);
    run(sine(1000, 0.5)); // the 5 ms fade back
    const std::size_t from = m_out.size();
    for (int b = 0; b < 3; ++b) {
        run(sine(1000, 0.5));
    }
    for (std::size_t i = from; i < m_out.size(); ++i) {
        ASSERT_EQ(m_in[i], m_out[i]) << "sample " << i;
    }
}

TEST_F(ReleaseFxHostTest, BackspinPlaysBackwardAndEndsSilent) {
    const auto ramp = [](int frame) { return static_cast<float>(frame) * 1e-4f; };
    for (int b = 0; b < 8; ++b) {
        run(ramp);
    }
    const int press = m_frame;
    m_pRelease->set(3);
    for (int b = 0; b < 4; ++b) {
        run(ramp);
    }
    // After the 5 ms fade in, the sound runs backwards: it falls.
    for (int f = press + 250; f < press + 450; ++f) {
        ASSERT_LT(left(f), left(f - 1)) << "frame " << f - press;
    }
    // After the beat length it is silent while held.
    for (int f = press + kBeatFrames + 1; f < press + 4 * kFrames; ++f) {
        ASSERT_EQ(0.0f, left(f)) << "frame " << f - press;
    }
}

// A push and a release between two buffers end released (the host reads
// the control at the start of a buffer).
TEST_F(ReleaseFxHostTest, PushAndReleaseBetweenBuffersEndsReleased) {
    run(sine(700, 0.5));
    m_pRelease->set(1);
    m_pRelease->set(0);
    const std::size_t from = m_out.size();
    for (int b = 0; b < 4; ++b) {
        run(sine(700, 0.5));
    }
    for (std::size_t i = from; i < m_out.size(); ++i) {
        ASSERT_EQ(m_in[i], m_out[i]) << "sample " << i;
    }
}

TEST_F(ReleaseFxHostTest, MemoryPerDeckIsAtMost25Megabytes) {
    std::size_t bytes = 0;
    for (const auto& output : {m_main, m_headphone}) {
        const PadFxHostState* pState = m_host.state(m_deck, output);
        ASSERT_TRUE(pState);
        bytes += pState->bytes();
    }
    std::cout << "[ MEMORY   ] PadFxHost per deck: " << bytes << " bytes" << std::endl;
    EXPECT_LE(bytes, 25u * 1024u * 1024u);
}

class ReleaseFxManagerTest : public MixxxTest {
  protected:
    void SetUp() override {
        auto pFactory = std::make_shared<ChannelHandleFactory>();
        m_pEffectsManager = std::make_shared<EffectsManager>(config(), pFactory);
        const QString mainGroup = QStringLiteral("[MasterOutput]");
        m_pEffectsManager->registerInputChannel(
                ChannelHandleAndGroup(pFactory->getOrCreateHandle(mainGroup), mainGroup));
        const QString mainOut = QStringLiteral("[Master]");
        m_pEffectsManager->registerOutputChannel(
                ChannelHandleAndGroup(pFactory->getOrCreateHandle(mainOut), mainOut));
        const ChannelHandleAndGroup deck(pFactory->getOrCreateHandle(kDeck), kDeck);
        m_pEffectsManager->registerInputChannel(deck);
        m_pEffectsManager->addDeck(deck);
        m_pEffectsManager->setup();
        QCoreApplication::processEvents();
    }
    void TearDown() override {
        m_pEffectsManager.reset();
    }
    static double get(const QString& group, const QString& item) {
        return ControlObject::get(ConfigKey(group, item));
    }
    static void set(const QString& group, const QString& item, double value) {
        ControlObject::set(ConfigKey(group, item), value);
        QCoreApplication::processEvents();
    }
    std::shared_ptr<EffectsManager> m_pEffectsManager;
};

const QString kRelease = QStringLiteral("[ReleaseFX]");
const QString kUnit = QStringLiteral("[EffectRack1_EffectUnit1]");
const QString kSlot = QStringLiteral("[EffectRack1_EffectUnit1_Effect1]");
const QString kHostGroup = QStringLiteral("[PadFX_[Channel1]]");

TEST_F(ReleaseFxManagerTest, HoldCancelsBeatFxAndPlaysOnTheRoutedDeck) {
    set(kSlot, QStringLiteral("enabled"), 1);
    set(kUnit, QStringLiteral("group_[Channel1]_enable"), 1);
    set(kRelease, QStringLiteral("type"), 2); // BACKSPIN
    set(kRelease, QStringLiteral("hold"), 1);
    EXPECT_EQ(0.0, get(kSlot, QStringLiteral("enabled")));
    EXPECT_EQ(3.0, get(kHostGroup, QStringLiteral("release")));
    EXPECT_EQ(1.0, get(kRelease, QStringLiteral("active")));
    set(kRelease, QStringLiteral("hold"), 0);
    EXPECT_EQ(0.0, get(kHostGroup, QStringLiteral("release")));
    EXPECT_EQ(0.0, get(kRelease, QStringLiteral("active")));
}

TEST_F(ReleaseFxManagerTest, ADeckNotRoutedToUnitOneStaysDry) {
    set(kUnit, QStringLiteral("group_[Channel1]_enable"), 0);
    set(kRelease, QStringLiteral("hold"), 1);
    EXPECT_EQ(0.0, get(kHostGroup, QStringLiteral("release")));
    EXPECT_EQ(1.0, get(kRelease, QStringLiteral("active")));
}

TEST_F(ReleaseFxManagerTest, ApplyOnCfxTurnsTheCfxOff) {
    m_pEffectsManager->pressSoundColorFx(0, false);
    QCoreApplication::processEvents();
    ASSERT_EQ(1.0, get(QStringLiteral("[SoundColorFX]"), QStringLiteral("cfx1")));
    set(kRelease, QStringLiteral("hold"), 1);
    set(kRelease, QStringLiteral("hold"), 0);
    EXPECT_EQ(1.0, get(QStringLiteral("[SoundColorFX]"), QStringLiteral("cfx1")));
    set(kRelease, QStringLiteral("apply_on_cfx"), 1);
    set(kRelease, QStringLiteral("hold"), 1);
    EXPECT_EQ(0.0, get(QStringLiteral("[SoundColorFX]"), QStringLiteral("cfx1")));
}

TEST_F(ReleaseFxManagerTest, DefaultsAreEchoAndOneBeat) {
    EXPECT_EQ(0.0, get(kRelease, QStringLiteral("type")));
    EXPECT_EQ(4.0, get(kRelease, QStringLiteral("beat")));
    EXPECT_EQ(0.0, get(kRelease, QStringLiteral("apply_on_cfx")));
}

} // namespace
// End of AI-generated text.

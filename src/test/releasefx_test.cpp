// AI-generated (Claude Code). Start of AI-generated text.
// Tests of the Mix Two RELEASE FX: the per-deck host (PadFxHostEffect) and
// the rules (PadFxManager, through EffectsManager).
#include <gtest/gtest.h>

#include <QCoreApplication>
#include <atomic>
#include <cmath>
#include <functional>
#include <iostream>
#include <memory>
#include <thread>
#include <vector>

#include "control/controlobject.h"
#include "effects/backends/builtin/padfxhosteffect.h"
#include "effects/effectsmanager.h"
#include "effects/visibleeffectslist.h"
#include "engine/channelhandle.h"
#include "engine/effects/groupfeaturestate.h"
#include "test/mixxxtest.h"
#include "util/samplebuffer.h"

namespace {

const QString kDeck = QStringLiteral("[Channel1]");
constexpr int kFrames = 256;
constexpr int kBeatFrames = 480; // one beat of 0.01 s at 48 kHz

std::function<float(int)> sine(double hz, double amplitude) {
    return [hz, amplitude](int frame) {
        return static_cast<float>(amplitude * std::sin(2.0 * M_PI * hz * frame / 48000));
    };
}

float largestStep(const std::vector<float>& v) {
    float result = 0;
    for (std::size_t i = 2; i < v.size(); ++i) {
        result = std::max(result, std::abs(v[i] - v[i - 2]));
    }
    return result;
}

// A PadFxHostEffect for one deck, with the main and headphone outputs.
class HostRig {
  public:
    explicit HostRig(const QString& deck = kDeck) {
        m_deck = m_factory.getOrCreateHandle(deck);
        m_main = m_factory.getOrCreateHandle(QStringLiteral("[Master]"));
        m_headphone = m_factory.getOrCreateHandle(QStringLiteral("[Headphone]"));
        const QSet<ChannelHandleAndGroup> inputs = {ChannelHandleAndGroup(m_deck, deck)};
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
            in[f * 2] = in[f * 2 + 1] = signal(frame + f);
        }
        m_host.process(m_deck,
                m_main,
                in.data(),
                out.data(),
                m_parameters,
                EffectEnableState::Enabled,
                m_features);
        for (int i = 0; i < kFrames * 2; ++i) {
            this->in.push_back(in[i]);
            this->out.push_back(out[i]);
        }
        frame += kFrames;
    }
    void runSilence(int buffers) {
        for (int b = 0; b < buffers; ++b) {
            run([](int) { return 0.0f; });
        }
    }
    float left(int f) const {
        return out[f * 2];
    }
    std::size_t bytesPerDeck() const {
        return m_host.state(m_deck, m_main)->bytes() + m_host.state(m_deck, m_headphone)->bytes();
    }

    std::vector<float> in;
    std::vector<float> out;
    int frame = 0;

  private:
    ChannelHandleFactory m_factory;
    ChannelHandle m_deck;
    ChannelHandle m_main;
    ChannelHandle m_headphone;
    mixxx::EngineParameters m_parameters{mixxx::audio::SampleRate(48000), kFrames};
    GroupFeatureState m_features;
    PadFxHostEffect m_host;
};

class ReleaseFxHostTest : public MixxxTest {
  protected:
    void SetUp() override {
        const QString group = PadFxHostEffect::deckGroup(kDeck);
        m_pRelease = std::make_unique<ControlObject>(ConfigKey(group, QStringLiteral("release")));
        m_pBeat = std::make_unique<ControlObject>(ConfigKey(group, QStringLiteral("release_beat")));
        m_pBeat->set(4); // one beat
        m_pRig = std::make_unique<HostRig>();
    }

    std::unique_ptr<ControlObject> m_pRelease;
    std::unique_ptr<ControlObject> m_pBeat;
    std::unique_ptr<HostRig> m_pRig;
};

TEST_F(ReleaseFxHostTest, IdleIsBitExact) {
    for (int b = 0; b < 10; ++b) {
        m_pRig->run(sine(700, 1.5));
    }
    for (std::size_t i = 0; i < m_pRig->out.size(); ++i) {
        ASSERT_EQ(m_pRig->in[i], m_pRig->out[i]) << "sample " << i;
    }
}

TEST_F(ReleaseFxHostTest, EchoRepeatsTheLastBeatAndFades) {
    m_pRig->runSilence(4);
    m_pRig->run([](int frame) { return frame == 4 * kFrames + 16 ? 1.0f : 0.0f; });
    const int press = m_pRig->frame; // the impulse is 240 frames before it
    m_pRelease->set(1);
    m_pRig->runSilence(10);
    EXPECT_NEAR(0.6f, m_pRig->left(press + 240), 1e-4);
    EXPECT_NEAR(0.36f, m_pRig->left(press + 240 + kBeatFrames), 1e-4);
    EXPECT_NEAR(0.0f, m_pRig->left(press + 100), 1e-6);
}

TEST_F(ReleaseFxHostTest, EchoTailContinuesAfterRelease) {
    m_pRig->runSilence(4);
    m_pRig->run([](int frame) { return frame == 4 * kFrames + 16 ? 1.0f : 0.0f; });
    const int press = m_pRig->frame;
    m_pRelease->set(1);
    m_pRig->runSilence(3);
    m_pRelease->set(0); // the sound returns; the repeats ring out
    m_pRig->runSilence(10);
    EXPECT_NEAR(0.216f, m_pRig->left(press + 240 + 2 * kBeatFrames), 1e-4);
    EXPECT_NEAR(0.1296f, m_pRig->left(press + 240 + 3 * kBeatFrames), 1e-4);
}

// A new ECHO push while the repeats of the last one ring: the old repeats
// fade out and the new ones in, so no sample jumps.
TEST_F(ReleaseFxHostTest, NewEchoPushWhileTheTailRingsDoesNotClick) {
    const auto dc = [](int) { return 0.5f; };
    for (int b = 0; b < 8; ++b) {
        m_pRig->run(dc);
    }
    m_pRelease->set(1);
    m_pRig->run(dc);
    m_pRig->run(dc);
    m_pRelease->set(0);
    m_pRig->run(dc);
    m_pRig->run(dc);
    m_pRig->run(dc);
    m_pRelease->set(1); // the repeats still ring here
    for (int b = 0; b < 6; ++b) {
        m_pRig->run(dc);
    }
    // The steady parts change by at most 0.5 / 240 (the 5 ms fades) and
    // 0.3 / 96 (the 2 ms loop seams) per frame.
    EXPECT_LE(largestStep(m_pRig->out), 0.02f);
}

TEST_F(ReleaseFxHostTest, VinylBrakeStopsInTheBeatAndTheReleaseReturnsTheSound) {
    for (int b = 0; b < 8; ++b) {
        m_pRig->run(sine(1000, 0.5));
    }
    const int press = m_pRig->frame;
    m_pRelease->set(2);
    for (int b = 0; b < 6; ++b) {
        m_pRig->run(sine(1000, 0.5));
    }
    for (int f = press + kBeatFrames + 100; f < press + 6 * kFrames; ++f) {
        ASSERT_LT(std::abs(m_pRig->left(f)), 0.01f) << "frame " << f - press;
    }
    m_pRelease->set(0);
    m_pRig->run(sine(1000, 0.5)); // the 5 ms fade back
    const std::size_t from = m_pRig->out.size();
    for (int b = 0; b < 3; ++b) {
        m_pRig->run(sine(1000, 0.5));
    }
    for (std::size_t i = from; i < m_pRig->out.size(); ++i) {
        ASSERT_EQ(m_pRig->in[i], m_pRig->out[i]) << "sample " << i;
    }
}

TEST_F(ReleaseFxHostTest, BackspinPlaysBackwardAndEndsSilent) {
    const auto ramp = [](int frame) { return static_cast<float>(frame) * 1e-4f; };
    for (int b = 0; b < 8; ++b) {
        m_pRig->run(ramp);
    }
    const int press = m_pRig->frame;
    m_pRelease->set(3);
    for (int b = 0; b < 4; ++b) {
        m_pRig->run(ramp);
    }
    // After the 5 ms fade in, the sound runs backwards: it falls.
    for (int f = press + 250; f < press + 450; ++f) {
        ASSERT_LT(m_pRig->left(f), m_pRig->left(f - 1)) << "frame " << f - press;
    }
    // After the beat length it is silent while held.
    for (int f = press + kBeatFrames + 1; f < press + 4 * kFrames; ++f) {
        ASSERT_EQ(0.0f, m_pRig->left(f)) << "frame " << f - press;
    }
}

// A push and a release between two buffers end released (the host reads
// the control at the start of a buffer).
TEST_F(ReleaseFxHostTest, PushAndReleaseBetweenBuffersEndsReleased) {
    m_pRig->run(sine(700, 0.5));
    m_pRelease->set(1);
    m_pRelease->set(0);
    const std::size_t from = m_pRig->out.size();
    for (int b = 0; b < 4; ++b) {
        m_pRig->run(sine(700, 0.5));
    }
    for (std::size_t i = from; i < m_pRig->out.size(); ++i) {
        ASSERT_EQ(m_pRig->in[i], m_pRig->out[i]) << "sample " << i;
    }
}

TEST_F(ReleaseFxHostTest, MemoryPerDeckIsAtMost25Megabytes) {
    const std::size_t bytes = m_pRig->bytesPerDeck();
    std::cout << "[ MEMORY   ] Release FX per deck: " << bytes << " bytes" << std::endl;
    EXPECT_LE(bytes, 25u * 1024u * 1024u);
}

class ReleaseFxManagerTest : public MixxxTest {
  protected:
    void SetUp() override {
        m_pFactory = std::make_shared<ChannelHandleFactory>();
        m_pEffectsManager = std::make_shared<EffectsManager>(config(), m_pFactory);
        const QString mainGroup = QStringLiteral("[MasterOutput]");
        m_pEffectsManager->registerInputChannel(
                ChannelHandleAndGroup(m_pFactory->getOrCreateHandle(mainGroup), mainGroup));
        const QString mainOut = QStringLiteral("[Master]");
        m_pEffectsManager->registerOutputChannel(
                ChannelHandleAndGroup(m_pFactory->getOrCreateHandle(mainOut), mainOut));
        addDeck(kDeck);
        m_pEffectsManager->setup();
        QCoreApplication::processEvents();
    }
    void TearDown() override {
        m_pEffectsManager.reset();
    }
    void addDeck(const QString& group) {
        const ChannelHandleAndGroup deck(m_pFactory->getOrCreateHandle(group), group);
        m_pEffectsManager->registerInputChannel(deck);
        m_pEffectsManager->addDeck(deck);
    }
    static double get(const QString& group, const QString& item) {
        return ControlObject::get(ConfigKey(group, item));
    }
    static void set(const QString& group, const QString& item, double value) {
        ControlObject::set(ConfigKey(group, item), value);
        QCoreApplication::processEvents();
    }
    // Sets a control from another thread, while this thread does not run
    // its event loop.
    static void setFromThread(const QString& group, const QString& item, double value) {
        std::thread thread([&]() { ControlObject::set(ConfigKey(group, item), value); });
        thread.join();
    }
    std::shared_ptr<ChannelHandleFactory> m_pFactory;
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

// A push from a controller thread acts in the next buffer, also while the
// main thread does not run its event loop; the same for the release.
TEST_F(ReleaseFxManagerTest, HoldFromAnotherThreadActsInTheNextBuffer) {
    set(kUnit, QStringLiteral("group_[Channel1]_enable"), 1);
    set(kRelease, QStringLiteral("type"), 1); // VINYL BRAKE
    set(kRelease, QStringLiteral("beat"), 3); // 1/2 beat = 240 frames
    HostRig rig;
    for (int b = 0; b < 4; ++b) {
        rig.run(sine(1000, 0.5));
    }
    setFromThread(kRelease, QStringLiteral("hold"), 1);
    EXPECT_EQ(0.0, get(kSlot, QStringLiteral("enabled")));
    const int press = rig.frame;
    rig.run(sine(1000, 0.5));
    rig.run(sine(1000, 0.5));
    for (int f = press + 300; f < press + 2 * kFrames; ++f) {
        ASSERT_LT(std::abs(rig.left(f)), 0.01f) << "frame " << f - press;
    }
    setFromThread(kRelease, QStringLiteral("hold"), 0);
    rig.run(sine(1000, 0.5)); // the 5 ms fade back
    const std::size_t from = rig.out.size();
    rig.run(sine(1000, 0.5));
    for (std::size_t i = from; i < rig.out.size(); ++i) {
        ASSERT_EQ(rig.in[i], rig.out[i]) << "sample " << i;
    }
}

// A push and a release at the same time on two threads: the command always
// ends as the last state of the button says.
TEST_F(ReleaseFxManagerTest, PushAndReleaseOnTwoThreadsEndConsistent) {
    set(kUnit, QStringLiteral("group_[Channel1]_enable"), 1);
    for (int i = 0; i < 300; ++i) {
        std::atomic<bool> go{false};
        std::thread push([&]() {
            while (!go.load()) {
            }
            ControlObject::set(ConfigKey(kRelease, QStringLiteral("hold")), 1);
        });
        std::thread release([&]() {
            while (!go.load()) {
            }
            ControlObject::set(ConfigKey(kRelease, QStringLiteral("hold")), 0);
        });
        go.store(true);
        push.join();
        release.join();
        const double hold = get(kRelease, QStringLiteral("hold"));
        ASSERT_EQ(hold > 0 ? 1.0 : 0.0, get(kHostGroup, QStringLiteral("release")))
                << "round " << i;
        ControlObject::set(ConfigKey(kRelease, QStringLiteral("hold")), 0);
    }
}

TEST_F(ReleaseFxManagerTest, ADeckAddedLaterJoins) {
    const QString deck2 = QStringLiteral("[Channel2]");
    addDeck(deck2);
    set(kUnit, QStringLiteral("group_[Channel2]_enable"), 1);
    setFromThread(kRelease, QStringLiteral("hold"), 1);
    EXPECT_EQ(1.0, get(PadFxHostEffect::deckGroup(deck2), QStringLiteral("release")));
    setFromThread(kRelease, QStringLiteral("hold"), 0);
    EXPECT_EQ(0.0, get(PadFxHostEffect::deckGroup(deck2), QStringLiteral("release")));
}

TEST_F(ReleaseFxManagerTest, TheHostIsInNoEffectList) {
    for (const auto& pManifest : m_pEffectsManager->getVisibleEffectsList()->getList()) {
        EXPECT_FALSE(VisibleEffectsList::isInternal(pManifest)) << pManifest->id().toStdString();
    }
    const auto pHost = m_pEffectsManager->getBackendManager()->getManifest(
            PadFxHostEffect::getId(), EffectBackendType::BuiltIn);
    ASSERT_TRUE(pHost);
    EXPECT_TRUE(VisibleEffectsList::isInternal(pHost));
}

} // namespace
// End of AI-generated text.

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

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
// windows.h before psapi.h
#include <psapi.h>
#endif

#include "effects/padfx/padfxmanager.h"
#include "effects/padfx/padfxtable.h"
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
    explicit HostRig(const QString& deck = kDeck, int sampleRate = 48000)
            : m_parameters(mixxx::audio::SampleRate(sampleRate), kFrames) {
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
    void setBeatSeconds(double seconds) {
        m_features.beat_length = GroupFeatureBeatLength{seconds, 1.0};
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

// BEAT FX CH SELECT on MASTER: no deck is routed to the unit, but the
// Release FX must still play.
TEST_F(ReleaseFxManagerTest, MasterPlaysOnEveryDeck) {
    const ConfigKey mainKey(kUnit, QStringLiteral("group_[Master]_enable"));
    std::unique_ptr<ControlObject> pMainRoute;
    if (!ControlObject::getControl(mainKey, ControlFlag::AllowMissingOrInvalid)) {
        pMainRoute = std::make_unique<ControlObject>(mainKey);
    }
    addDeck(QStringLiteral("[Channel2]"));
    set(kUnit, QStringLiteral("group_[Channel1]_enable"), 0);
    set(kUnit, QStringLiteral("group_[Channel2]_enable"), 0);
    set(kUnit, QStringLiteral("group_[Master]_enable"), 1);
    set(kRelease, QStringLiteral("hold"), 1);
    EXPECT_EQ(1.0, get(kHostGroup, QStringLiteral("release")));
    EXPECT_EQ(1.0, get(QStringLiteral("[PadFX_[Channel2]]"), QStringLiteral("release")));
    set(kRelease, QStringLiteral("hold"), 0);
    EXPECT_EQ(0.0, get(kHostGroup, QStringLiteral("release")));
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

// ---- PAD FX ----

// The memory that the process holds (Windows: private bytes), or 0.
std::size_t processBytes() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX counters;
    if (K32GetProcessMemoryInfo(GetCurrentProcess(),
                reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
                sizeof(counters))) {
        return counters.PrivateUsage;
    }
#endif
    return 0;
}

double rms(const std::vector<float>& v, std::size_t begin, std::size_t end) {
    double sum = 0;
    for (std::size_t i = begin; i < end; ++i) {
        sum += static_cast<double>(v[i]) * v[i];
    }
    return std::sqrt(sum / static_cast<double>(end - begin));
}

class PadFxTest : public ReleaseFxManagerTest {
  protected:
    static QString deckGroup(const QString& deck = kDeck) {
        return PadFxHostEffect::deckGroup(deck);
    }
    // Presses (1) or releases (0) pad 1..8 of the deck in the current
    // bank and page.
    static void pad(int number, double value, const QString& deck = kDeck) {
        ControlObject::set(ConfigKey(deckGroup(deck), QStringLiteral("pad%1").arg(number)), value);
    }
    static void choose(int bank, int page, const QString& deck = kDeck) {
        ControlObject::set(ConfigKey(deckGroup(deck), QStringLiteral("bank")), bank);
        ControlObject::set(ConfigKey(deckGroup(deck), QStringLiteral("page")), page);
    }
    static double mask(const QString& deck = kDeck) {
        return get(deckGroup(deck), QStringLiteral("held_mask"));
    }
    static double active(int number) {
        return get(deckGroup(), QStringLiteral("pad%1_active").arg(number));
    }
    static double bit(int preset) {
        return static_cast<double>(1u << preset);
    }
};

TEST_F(PadFxTest, TheTableStartsWithTheProvisionalPresets) {
    for (int p = 0; p < 8; ++p) {
        EXPECT_EQ(padfx::kRoll, get(QStringLiteral("[PadFX]"), padfx::tableItem(p, "type")));
        EXPECT_EQ(p, get(QStringLiteral("[PadFX]"), padfx::tableItem(p, "beat")));
    }
    EXPECT_EQ(padfx::kReleaseVinylBrake,
            get(QStringLiteral("[PadFX]"), QStringLiteral("bank1_pad15_type")));
    EXPECT_EQ(padfx::kHpf, get(QStringLiteral("[PadFX]"), QStringLiteral("bank2_pad1_type")));
}

TEST_F(PadFxTest, TheTableIsSaved) {
    set(QStringLiteral("[PadFX]"), QStringLiteral("bank1_pad1_beat"), 6);
    set(QStringLiteral("[PadFX]"), QStringLiteral("bank2_pad3_type"), padfx::kEcho);
    m_pEffectsManager.reset();
    SetUp(); // the next start
    EXPECT_EQ(6.0, get(QStringLiteral("[PadFX]"), QStringLiteral("bank1_pad1_beat")));
    EXPECT_EQ(padfx::kEcho, get(QStringLiteral("[PadFX]"), QStringLiteral("bank2_pad3_type")));
}

TEST_F(PadFxTest, HoldOnAndReleaseOff) {
    choose(1, 1);
    pad(3, 1);
    EXPECT_EQ(bit(2), mask());
    EXPECT_EQ(1.0, active(3));
    pad(3, 0);
    EXPECT_EQ(0.0, mask());
    EXPECT_EQ(0.0, active(3));
}

TEST_F(PadFxTest, SeveralPadsAtOnce) {
    choose(1, 2);
    pad(1, 1); // ECHO 1/2
    pad(3, 1); // SPIRAL 1/2
    pad(5, 1); // TRANS 1/4
    EXPECT_EQ(bit(8) + bit(10) + bit(12), mask());
}

TEST_F(PadFxTest, TheSameEffectWithAnotherBeatOnlyPlaysTheLastPressed) {
    choose(1, 1);
    pad(1, 1); // ROLL 1/16
    pad(2, 1); // ROLL 1/8
    EXPECT_EQ(bit(1), mask());
    EXPECT_EQ(0.0, active(1));
    EXPECT_EQ(1.0, active(2));
    pad(2, 0); // the first pad is still held: its ROLL plays again
    EXPECT_EQ(bit(0), mask());
}

TEST_F(PadFxTest, AReleasePadTurnsTheOthersOff) {
    choose(1, 2);
    pad(1, 1); // ECHO
    pad(7, 1); // Release FX VINYL BRAKE
    EXPECT_EQ(0.0, mask());
    EXPECT_EQ(2.0, get(deckGroup(), QStringLiteral("release")));
    EXPECT_EQ(4.0, get(deckGroup(), QStringLiteral("release_beat")));
    pad(7, 0); // the original sound returns, also with the ECHO pad held
    EXPECT_EQ(0.0, get(deckGroup(), QStringLiteral("release")));
    EXPECT_EQ(0.0, mask());
    pad(1, 0);
    pad(1, 1); // a new press plays it again
    EXPECT_EQ(bit(8), mask());
}

TEST_F(PadFxTest, AHoldOnReleasePresetTogglesOnEachPress) {
    set(QStringLiteral("[PadFX]"), QStringLiteral("bank1_pad16_hold"), 1);
    choose(1, 2);
    pad(8, 1);
    pad(8, 0);
    EXPECT_EQ(3.0, get(deckGroup(), QStringLiteral("release")));
    pad(8, 1);
    pad(8, 0);
    EXPECT_EQ(0.0, get(deckGroup(), QStringLiteral("release")));
}

TEST_F(PadFxTest, TheBeatChangesWhileHeldAndResetsAfter) {
    const QString group = deckGroup();
    set(group, QStringLiteral("beat_up"), 1); // no pad held: nothing
    EXPECT_EQ(0.0, get(group, QStringLiteral("beat_offset")));
    choose(1, 1);
    pad(1, 1);
    set(group, QStringLiteral("beat_up"), 1);
    set(group, QStringLiteral("beat_up"), 0);
    EXPECT_EQ(1.0, get(group, QStringLiteral("beat_offset")));
    set(group, QStringLiteral("beat_down"), 1);
    set(group, QStringLiteral("beat_down"), 0);
    set(group, QStringLiteral("beat_down"), 1);
    EXPECT_EQ(-1.0, get(group, QStringLiteral("beat_offset")));
    pad(1, 0);
    EXPECT_EQ(0.0, get(group, QStringLiteral("beat_offset")));
}

TEST_F(PadFxTest, APageChangeWhileHeldKeepsTheEffect) {
    choose(1, 1);
    pad(4, 1);
    choose(2, 2);
    EXPECT_EQ(bit(3), mask());
    pad(4, 0);
    EXPECT_EQ(0.0, mask());
}

TEST_F(PadFxTest, APadPushAndReleaseOnTwoThreadsEndConsistent) {
    choose(1, 1);
    for (int i = 0; i < 300; ++i) {
        std::atomic<bool> go{false};
        std::thread push([&]() {
            while (!go.load()) {
            }
            pad(1, 1);
        });
        std::thread release([&]() {
            while (!go.load()) {
            }
            pad(1, 0);
        });
        go.store(true);
        push.join();
        release.join();
        const bool held = get(deckGroup(), QStringLiteral("pad1")) > 0;
        ASSERT_EQ(held ? bit(0) : 0.0, mask()) << "round " << i;
        pad(1, 0);
    }
}

// AI-generated (Claude Code). Start of AI-generated text.
namespace {
std::atomic<int> s_hookCalls{0};
std::atomic<bool> s_firstMayGo{false};
// Holds the first press that reaches the hook until the test lets it go.
void holdFirstPress(unsigned order) {
    Q_UNUSED(order);
    if (s_hookCalls.fetch_add(1) == 0) {
        while (!s_firstMayGo.load()) {
            std::this_thread::yield();
        }
    }
}
} // namespace

// A push, a release and a new push of one pad on three threads: the first
// push writes last, but the new push (page 2: preset 8) is what plays.
TEST_F(PadFxTest, APushAReleaseAndANewPushOnThreeThreadsPlayTheNewPush) {
    choose(1, 1);
    s_hookCalls.store(0);
    s_firstMayGo.store(false);
    PadFxManager::s_pressHookForTest.store(&holdFirstPress);
    std::thread first([]() { pad(1, 1); }); // page 1: preset 0, held in the hook
    while (s_hookCalls.load() < 1) {
        std::this_thread::yield();
    }
    std::thread release([]() { pad(1, 0); });
    release.join();
    choose(1, 2);
    std::thread second([]() { pad(1, 1); });
    second.join();
    s_firstMayGo.store(true);
    first.join();
    PadFxManager::s_pressHookForTest.store(nullptr);
    EXPECT_EQ(bit(8), mask());
    pad(1, 0);
    EXPECT_EQ(0.0, mask());
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// A change of the table applies at the next press: a held pad keeps what
// it had at its press.
TEST_F(PadFxTest, ATableChangeAppliesAtTheNextPress) {
    choose(1, 1);
    HostRig rig;
    const auto noise = [](int frame) {
        const double x = std::sin(frame * 12.9898) * 43758.5453;
        return static_cast<float>(x - std::floor(x) - 0.5);
    };
    rig.run(noise);
    pad(2, 1); // ROLL 1/8 beat
    for (int b = 0; b < 20; ++b) {
        rig.run(noise);
    }
    set(QStringLiteral("[PadFX]"), QStringLiteral("bank1_pad2_type"), padfx::kNone);
    // Another pad makes the manager compute again.
    pad(5, 1);
    pad(5, 0);
    EXPECT_EQ(bit(1), mask());
    const int from = rig.frame;
    for (int b = 0; b < 20; ++b) {
        rig.run(noise);
    }
    float largest = 0;
    // After the 5 ms fade of pad 5.
    for (int f = from + 4 * kFrames; f < rig.frame; ++f) {
        largest = std::max(largest, std::abs(rig.left(f) - noise(f)));
    }
    EXPECT_GT(largest, 0.1f); // the roll still plays
    pad(2, 0);
    pad(2, 1); // now NONE
    EXPECT_EQ(0.0, mask());
    pad(2, 0);
}
// End of AI-generated text.

TEST_F(PadFxTest, ADeckAddedLaterHasPads) {
    const QString deck2 = QStringLiteral("[Channel2]");
    addDeck(deck2);
    choose(2, 1, deck2);
    std::thread thread([&]() { pad(2, 1, deck2); });
    thread.join();
    EXPECT_EQ(bit(17), mask(deck2));
    EXPECT_EQ(0.0, mask());
}

// The host: a pad acts in the next buffer, also when pushed from another
// thread while the main thread does not run its event loop.
TEST_F(PadFxTest, AHpfPadActsInTheNextBufferAndItsReleaseReturnsTheSound) {
    choose(2, 1);
    set(QStringLiteral("[PadFX]"), QStringLiteral("bank2_pad1_level"), 1.0);
    HostRig rig;
    const auto low = sine(100, 0.5);
    for (int b = 0; b < 4; ++b) {
        rig.run(low);
    }
    std::thread press([]() { pad(1, 1); });
    press.join();
    for (int b = 0; b < 8; ++b) {
        rig.run(low);
    }
    const std::size_t end = rig.out.size();
    EXPECT_LT(rms(rig.out, end - 512, end), 0.3 * rms(rig.in, end - 512, end));
    std::thread release([]() { pad(1, 0); });
    release.join();
    rig.run(low); // the 5 ms fade back
    const std::size_t from = rig.out.size();
    rig.run(low);
    rig.run(low);
    for (std::size_t i = from; i < rig.out.size(); ++i) {
        ASSERT_EQ(rig.in[i], rig.out[i]) << "sample " << i;
    }
}

TEST_F(PadFxTest, AnEchoTailIsNotCutAtTheRelease) {
    choose(1, 2);
    HostRig rig;
    rig.runSilence(2);
    pad(1, 1); // ECHO 1/2 beat = 240 frames
    rig.runSilence(1); // the 5 ms fade in
    rig.run([](int frame) { return frame == 3 * kFrames + 10 ? 1.0f : 0.0f; });
    pad(1, 0);
    const std::size_t from = rig.out.size();
    rig.runSilence(8);
    EXPECT_GT(rms(rig.out, from, rig.out.size()), 1e-3);
}

// ROLL 8 beats at 128 BPM at 96 kHz (3.75 s = 360000 frames) does not fit in
// the 3 s of the Pad FX ROLL at 96 kHz: it repeats 4 beats (1.875 s = 180000
// frames), not 3 s, which is off the beat.
// Mix Two: this test played at 48 kHz with 2 s of memory before ROLL got 6 s
// at 48 kHz; at 96 kHz it keeps testing the halving.
TEST_F(PadFxTest, ARollThatDoesNotFitStaysOnTheBeat) {
    constexpr int kFourBeats = 180000;
    choose(1, 1);
    HostRig rig(kDeck, 96000);
    rig.setBeatSeconds(60.0 / 128.0);
    const auto noise = [](int frame) {
        const double x = std::sin(frame * 12.9898) * 43758.5453;
        return static_cast<float>(x - std::floor(x) - 0.5);
    };
    rig.run(noise);
    const int start = rig.frame;
    pad(8, 1); // ROLL 8 beats
    while (rig.frame < start + kFourBeats + 8 * kFrames) {
        rig.run(noise);
    }
    // The repeat is where the beat is, within 2 frames. Noise matches itself
    // at one shift only.
    float smallest = 1;
    for (int shift = -2; shift <= 2; ++shift) {
        float largest = 0;
        for (int f = 2 * kFrames; f < 7 * kFrames; ++f) {
            largest = std::max(largest,
                    std::abs(noise(start + f) - rig.left(start + kFourBeats + shift + f)));
        }
        smallest = std::min(smallest, largest);
    }
    EXPECT_LT(smallest, 1e-4f);
}

// AI-generated (Claude Code). Start of AI-generated text.
// ROLL and SLIP ROLL hold 8 beats at 80 BPM at 48 kHz (6 s): 8 beats is a
// default preset. What still does not fit (at 96 kHz) is halved, so the
// repeat stays on the beat. Pad 8 of bank 1, page 1 holds ROLL 8 beats.
void expectRollRepeatsAfter(PadFxTest* pTest,
        int sampleRate,
        double bpm,
        double expectedBeats) {
    SCOPED_TRACE(QStringLiteral("%1 Hz, %2 BPM").arg(sampleRate).arg(bpm).toStdString());
    HostRig rig(kDeck, sampleRate);
    const double beatSeconds = 60.0 / bpm;
    rig.setBeatSeconds(beatSeconds);
    const auto noise = [](int frame) {
        const double x = std::sin(frame * 12.9898) * 43758.5453;
        return static_cast<float>(x - std::floor(x) - 0.5);
    };
    rig.run(noise);
    const int start = rig.frame;
    ControlObject::set(ConfigKey(PadFxHostEffect::deckGroup(kDeck), QStringLiteral("pad8")), 1);
    const int loop = static_cast<int>(std::lround(expectedBeats * beatSeconds * sampleRate));
    while (rig.frame < start + loop + 8 * kFrames) {
        rig.run(noise);
    }
    ControlObject::set(ConfigKey(PadFxHostEffect::deckGroup(kDeck), QStringLiteral("pad8")), 0);
    // The repeat is where the beat is, within 2 frames. Noise matches itself
    // at one shift only.
    float smallest = 1;
    for (int shift = -2; shift <= 2; ++shift) {
        float largest = 0;
        for (int f = 2 * kFrames; f < 7 * kFrames; ++f) {
            largest = std::max(largest,
                    std::abs(noise(start + f) - rig.left(start + loop + shift + f)));
        }
        smallest = std::min(smallest, largest);
    }
    EXPECT_LT(smallest, 1e-4f);
    // And not earlier: half the loop later the sound is still the live
    // sound, not the recording (a halved loop would repeat here).
    float halfSmallest = 1;
    for (int shift = -2; shift <= 2; ++shift) {
        float largest = 0;
        for (int f = 2 * kFrames; f < 7 * kFrames; ++f) {
            largest = std::max(largest,
                    std::abs(noise(start + f) - rig.left(start + loop / 2 + shift + f)));
        }
        halfSmallest = std::min(halfSmallest, largest);
    }
    EXPECT_GT(halfSmallest, 0.1f);
    Q_UNUSED(pTest);
}

TEST_F(PadFxTest, ARollOf8BeatsStaysOnTheBeatAt80And128And174Bpm) {
    choose(1, 1);
    expectRollRepeatsAfter(this, 48000, 80, 8);
    expectRollRepeatsAfter(this, 48000, 128, 8);
    expectRollRepeatsAfter(this, 48000, 174, 8);
}

TEST_F(PadFxTest, ARollOf8BeatsIsHalvedAt96kHzWhenItDoesNotFit) {
    choose(1, 1);
    expectRollRepeatsAfter(this, 96000, 80, 4);  // 6 s does not fit: 3 s
    expectRollRepeatsAfter(this, 96000, 128, 4); // 3.75 s does not fit
    expectRollRepeatsAfter(this, 96000, 174, 8); // 2.76 s fits
}

TEST_F(PadFxTest, ASlipRollHolds6SecondsAt48kHz) {
    // Pad 8 of bank 1 becomes SLIP ROLL with its 8 beats.
    set(QStringLiteral("[PadFX]"), QStringLiteral("bank1_pad8_type"), padfx::kSlipRoll);
    choose(1, 1);
    expectRollRepeatsAfter(this, 48000, 80, 8);
}
// End of AI-generated text.

TEST_F(PadFxTest, TwoPadsPlayAtOnce) {
    choose(2, 1);
    HostRig rig;
    pad(1, 1); // HPF
    pad(3, 1); // NOISE
    EXPECT_EQ(1.0, active(1));
    EXPECT_EQ(1.0, active(3));
    for (int b = 0; b < 8; ++b) {
        rig.runSilence(1);
    }
    const std::size_t end = rig.out.size();
    EXPECT_GT(rms(rig.out, end - 512, end), 1e-3); // the noise
}

TEST_F(PadFxTest, IdleIsBitExact) {
    HostRig rig;
    for (int b = 0; b < 6; ++b) {
        rig.run(sine(700, 1.5));
    }
    for (std::size_t i = 0; i < rig.out.size(); ++i) {
        ASSERT_EQ(rig.in[i], rig.out[i]) << "sample " << i;
    }
}

TEST_F(PadFxTest, EveryPresetOfBothBanksStaysFinite) {
    HostRig rig;
    for (int bank = 1; bank <= padfx::kNumBanks; ++bank) {
        for (int page = 1; page <= padfx::kNumPages; ++page) {
            choose(bank, page);
            for (int number = 1; number <= padfx::kPadsPerPage; ++number) {
                pad(number, 1);
                for (int b = 0; b < 6; ++b) {
                    rig.run(sine(230, 3.0));
                }
                pad(number, 0);
                rig.runSilence(4);
            }
        }
    }
    for (std::size_t i = 0; i < rig.out.size(); ++i) {
        ASSERT_TRUE(std::isfinite(rig.out[i]) && std::abs(rig.out[i]) < 50.0f) << "sample " << i;
    }
}

TEST_F(PadFxTest, MemoryWithAllTypesIsAtMost32MegabytesPerDeck) {
    // Mix Two: the limit is 32 MB since ROLL and SLIP ROLL hold 6 s.
    // The most of three tries: freed memory of earlier tests that the
    // process still holds can make one try read too low.
    std::size_t bytes = 0;
    std::size_t hostBuffers = 0;
    for (int i = 0; i < 3; ++i) {
        const std::size_t before = processBytes();
        auto pRig = std::make_unique<HostRig>();
        const std::size_t after = processBytes();
        bytes = std::max(bytes, after > before ? after - before : 0);
        hostBuffers = pRig->bytesPerDeck();
    }
    std::cout << "[ MEMORY   ] Pad FX and Release FX per deck (process): " << bytes
              << " bytes; Release FX buffers alone: " << hostBuffers << " bytes" << std::endl;
    EXPECT_LE(bytes, 32u * 1024u * 1024u);
}

} // namespace
// End of AI-generated text.

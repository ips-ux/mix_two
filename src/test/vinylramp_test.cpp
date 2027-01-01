// AI-generated (Claude Code). Start of AI-generated text.
#include <gtest/gtest.h>

#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "control/controlobject.h"
#include "engine/channels/enginedeck.h"
#include "engine/enginebuffer.h"
#include "engine/sync/enginesync.h"
#include "engine/sync/syncable.h"
#include "mixer/basetrackplayer.h"
#include "test/mockedenginebackendtest.h"
#include "test/signalpathtest.h"
#include "track/beats.h"
#include "track/track.h"
#include "util/math.h"
#include "util/time.h"

namespace {

/// Sets a control if it exists (the red run ran before the ramp controls).
void setIfExists(const ConfigKey& key, double value) {
    if (ControlObject* pControl =
                    ControlObject::getControl(key, ControlFlag::NoAssertIfMissing)) {
        pControl->set(value);
    }
}

/// Mix Two: the vinyl brake and start of PLAY / PAUSE
/// ([ChannelN],vinyl_brake_time and vinyl_start_time, seconds from full
/// speed to a stop and back). The mocked scaler makes speeds exact.
class VinylRampTest : public MockedEngineBackendTest {
  protected:
    static constexpr double kFrames = 512.0;

    VinylRampTest() {
        mixxx::Time::setTestMode(true);
    }
    ~VinylRampTest() override {
        mixxx::Time::setTestMode(false);
    }
    static double bufferSeconds() {
        return kFrames /
                ControlObject::get(ConfigKey(QStringLiteral("[App]"),
                        QStringLiteral("samplerate")));
    }
    void ProcessBuffer() {
        mixxx::Time::addTestTime(
                std::chrono::nanoseconds(std::llround(bufferSeconds() * 1e9)));
        MockedEngineBackendTest::ProcessBuffer();
    }
    void process(int buffers) {
        for (int i = 0; i < buffers; ++i) {
            ProcessBuffer();
        }
    }
    /// Processes one buffer and returns how far the track moved.
    double step() {
        const double before = pos();
        ProcessBuffer();
        return pos() - before;
    }
    double pos() const {
        return m_pChannel1->getEngineBuffer()->getPlayPos().value();
    }
    void set(const char* name, double value) {
        setIfExists(ConfigKey(m_sGroup1, QString::fromLatin1(name)), value);
    }
    double get(const char* name) const {
        const ControlObject* pControl = ControlObject::getControl(
                ConfigKey(m_sGroup1, QString::fromLatin1(name)), ControlFlag::NoAssertIfMissing);
        return pControl ? pControl->get() : -1.0;
    }
};

TEST_F(VinylRampTest, TheTimesExistAndDefaultToZero) {
    EXPECT_DOUBLE_EQ(0.0, get("vinyl_brake_time"));
    EXPECT_DOUBLE_EQ(0.0, get("vinyl_start_time"));
}

TEST_F(VinylRampTest, BrakeTimeZeroStopsAtOnce) {
    set("play", 1.0);
    process(20);
    set("play", 0.0);
    EXPECT_DOUBLE_EQ(0.0, step());
}

TEST_F(VinylRampTest, BrakeStopsAfterTheSetTime) {
    set("vinyl_brake_time", 1.0);
    set("play", 1.0);
    process(20);
    set("play", 0.0);
    EXPECT_DOUBLE_EQ(0.0, get("play")); // the PLAY LED shows the stop at once
    const double start = pos();
    const int expectedBuffers = static_cast<int>(std::ceil(1.0 / bufferSeconds()));
    int moving = 0;
    double last = kFrames;
    for (int i = 0; i < expectedBuffers + 10; ++i) {
        const double moved = step();
        if (moved > 0.0) {
            ++moving;
            EXPECT_LE(moved, last + 1e-9) << "the brake only slows down";
            // Linear in time: buffer i moves 1 - (i + 1) dt / T of a buffer.
            EXPECT_NEAR(kFrames * (1.0 - (i + 1) * bufferSeconds()), moved, 0.01 * kFrames);
            last = moved;
        }
    }
    EXPECT_NEAR(expectedBuffers, moving, 1);
    // A linear stop over 1 s covers half a second of track.
    EXPECT_NEAR(0.5 * 44100.0, pos() - start, 0.01 * 44100.0);
}

TEST_F(VinylRampTest, StartReachesFullSpeedAfterTheSetTime) {
    set("vinyl_start_time", 0.5);
    process(2);
    const double start = pos();
    set("play", 1.0);
    const double first = step();
    EXPECT_GT(first, 0.0);
    EXPECT_LT(first, 0.1 * kFrames);
    process(static_cast<int>(std::ceil(0.5 / bufferSeconds())));
    EXPECT_DOUBLE_EQ(kFrames, step());
    // The ramp covers half of 0.5 s of track, then full speed.
    const double rampBuffers = 0.5 / bufferSeconds();
    const double buffers = std::ceil(rampBuffers) + 2;
    EXPECT_NEAR(0.25 * 44100.0 + (buffers - rampBuffers) * kFrames,
            pos() - start,
            0.02 * 44100.0);
}

TEST_F(VinylRampTest, PlayDuringABrakeActsAtOnce) {
    set("vinyl_brake_time", 2.0);
    set("play", 1.0);
    process(20);
    set("play", 0.0);
    process(20);
    set("play", 1.0);
    EXPECT_DOUBLE_EQ(kFrames, step());
}

TEST_F(VinylRampTest, PlayDuringABrakeWithAStartTimeRampsFromTheBrakeSpeed) {
    set("vinyl_brake_time", 1.0);
    set("vinyl_start_time", 1.0);
    set("play", 1.0);
    process(20);
    set("play", 0.0);
    process(43); // half way down
    const double slow = step();
    set("play", 1.0);
    const double next = step();
    EXPECT_GT(next, slow); // no jump to a stop or to full speed
    EXPECT_LT(next, slow + 0.05 * kFrames);
}

TEST_F(VinylRampTest, SlipBrakingReturnsToTheBackgroundOnPlay) {
    // DDJ-800 manual p.60: with SLIP on, PLAY / PAUSE stops slowly while the
    // background plays on; PLAY again plays from the background.
    set("vinyl_brake_time", 1.0);
    set("play", 1.0);
    process(10);
    set("slip_enabled", 1.0);
    process(10);
    const double before = pos();
    set("play", 0.0);
    process(120); // the brake ends after about 86 buffers
    EXPECT_DOUBLE_EQ(0.0, step());
    set("play", 1.0);
    ProcessBuffer();
    EXPECT_DOUBLE_EQ(before + 122 * kFrames, pos());
}

TEST_F(VinylRampTest, CueDuringABrakeStopsAtOnce) {
    set("vinyl_brake_time", 2.0);
    set("play", 1.0);
    process(20);
    set("play", 0.0);
    process(10);
    m_pChannel1->getEngineBuffer()->queueNewPlaypos(
            mixxx::audio::FramePos(1000.0), EngineBuffer::SEEK_EXACT);
    ProcessBuffer();
    EXPECT_DOUBLE_EQ(1000.0, pos());
    EXPECT_DOUBLE_EQ(0.0, step());
}

TEST_F(VinylRampTest, HotCueWhilePausedPlaysAtFullSpeed) {
    set("vinyl_start_time", 1.0);
    process(2);
    // A hot cue on a paused deck jumps and plays in the same buffer.
    m_pChannel1->getEngineBuffer()->queueNewPlaypos(
            mixxx::audio::FramePos(5000.0), EngineBuffer::SEEK_EXACT);
    set("play", 1.0);
    ProcessBuffer();
    EXPECT_DOUBLE_EQ(kFrames, step());
}

TEST_F(VinylRampTest, LoadDuringABrakeStopsAtOnce) {
    set("vinyl_brake_time", 2.0);
    set("play", 1.0);
    process(20);
    set("play", 0.0);
    process(5);
    m_pTrack1 = m_pMixerDeck1->loadFakeTrack(false, 0.0);
    process(2);
    EXPECT_DOUBLE_EQ(0.0, step());
}

TEST_F(VinylRampTest, TheBrakeHasVinylPitchWithKeylock) {
    set("vinyl_brake_time", 1.0);
    set("keylock", 1.0);
    set("play", 1.0);
    process(20);
    set("play", 0.0);
    process(40);
    // The linear (vinyl) scaler runs the brake; its tempo is the speed.
    EXPECT_LT(m_pMockScaleVinyl1->getProcessedTempo(), 0.7);
    EXPECT_GT(m_pMockScaleVinyl1->getProcessedTempo(), 0.4);
}

TEST_F(VinylRampTest, ABrakingLeaderDoesNotSlowItsFollower) {
    for (const auto& pTrack : {m_pTrack1, m_pTrack2}) {
        pTrack->trySetBeats(mixxx::Beats::fromConstTempo(pTrack->getSampleRate(),
                mixxx::audio::kStartFramePos,
                mixxx::Bpm(128)));
    }
    setIfExists(ConfigKey(m_sGroup1, "vinyl_brake_time"), 2.0);
    ControlObject::set(ConfigKey(m_sGroup1, "sync_leader"), 1.0);
    ControlObject::set(ConfigKey(m_sGroup2, "sync_enabled"), 1.0);
    ControlObject::set(ConfigKey(m_sGroup1, "play"), 1.0);
    ControlObject::set(ConfigKey(m_sGroup2, "play"), 1.0);
    process(20);
    ControlObject::set(ConfigKey(m_sGroup1, "play"), 0.0);
    double before = m_pChannel2->getEngineBuffer()->getPlayPos().value();
    for (int i = 0; i < 40; ++i) {
        ProcessBuffer();
        const double now = m_pChannel2->getEngineBuffer()->getPlayPos().value();
        EXPECT_NEAR(kFrames, now - before, 1.0) << "buffer " << i;
        before = now;
    }
    EXPECT_NEAR(128.0, ControlObject::get(ConfigKey(m_sGroup2, "bpm")), 1e-6);
}

// AI-generated (Claude Code). Start of AI-generated text.
TEST_F(VinylRampTest, ABrakeStopsAtTheTrackEnd) {
    set("vinyl_brake_time", 3.0);
    const double end = get("track_samples") / 2.0;
    m_pChannel1->getEngineBuffer()->queueNewPlaypos(
            mixxx::audio::FramePos(end - 0.2 * 44100.0), EngineBuffer::SEEK_EXACT);
    set("play", 1.0);
    process(5);
    set("play", 0.0);
    process(300); // longer than the brake
    EXPECT_LE(pos(), end + kFrames);
    EXPECT_DOUBLE_EQ(0.0, step());
    EXPECT_DOUBLE_EQ(0.0, get("play"));
    // A new PLAY and PAUSE at the end act as without a brake.
    m_pChannel1->getEngineBuffer()->queueNewPlaypos(
            mixxx::audio::FramePos(1000.0), EngineBuffer::SEEK_EXACT);
    process(1);
    set("play", 1.0);
    EXPECT_DOUBLE_EQ(kFrames, step());
}

TEST_F(VinylRampTest, ABrakeInReverseSlowsTheReversePlay) {
    set("vinyl_brake_time", 0.5);
    m_pChannel1->getEngineBuffer()->queueNewPlaypos(
            mixxx::audio::FramePos(200000.0), EngineBuffer::SEEK_EXACT);
    set("reverse", 1.0);
    set("play", 1.0);
    process(10);
    EXPECT_DOUBLE_EQ(-kFrames, step());
    const double start = pos();
    set("play", 0.0);
    double last = -kFrames;
    for (int i = 0; i < 60; ++i) {
        const double moved = step();
        EXPECT_LE(moved, 0.0);
        EXPECT_GE(moved, last - 1e-9) << "the reverse brake only slows down";
        last = moved;
    }
    // A linear stop over 0.5 s covers a quarter second of track, backwards.
    EXPECT_NEAR(-0.25 * 44100.0, pos() - start, 0.01 * 44100.0);
}

/// Sync with a brake or start: which deck leads, and the followers' tempo.
class VinylRampSyncTest : public VinylRampTest {
  protected:
    void SetUp() override {
        VinylRampTest::SetUp();
        for (const auto& pTrack : {m_pTrack1, m_pTrack2, m_pTrack3}) {
            pTrack->trySetBeats(mixxx::Beats::fromConstTempo(pTrack->getSampleRate(),
                    mixxx::audio::kStartFramePos,
                    mixxx::Bpm(128)));
        }
    }
    QString leader() const {
        for (const QString& group : {m_sGroup1, m_sGroup2, m_sGroup3, m_sInternalClockGroup}) {
            if (ControlObject::get(ConfigKey(group, "sync_leader")) > 0.0) {
                return group;
            }
        }
        return QStringLiteral("none");
    }
    double advance(EngineDeck* pChannel, double* pLast) const {
        const double now = pChannel->getEngineBuffer()->getPlayPos().value();
        const double moved = now - *pLast;
        *pLast = now;
        return moved;
    }
    /// The follower's beat distance minus the leader's, in -0.5 .. 0.5.
    double phaseOffset(const QString& follower, const QString& leaderGroup) const {
        double d = ControlObject::get(ConfigKey(follower, "beat_distance")) -
                ControlObject::get(ConfigKey(leaderGroup, "beat_distance"));
        d -= std::round(d);
        return d;
    }
    /// Deck 1 leads by itself (sync on all playing decks, no explicit
    /// leader), then brakes. Checks the other decks hold their tempo.
    void brakeTheLeader(const std::vector<QString>& others) {
        ControlObject::set(ConfigKey(m_sGroup1, "vinyl_brake_time"), 1.0);
        ControlObject::set(ConfigKey(m_sGroup1, "sync_enabled"), 1.0);
        ControlObject::set(ConfigKey(m_sGroup1, "play"), 1.0);
        process(5);
        for (const QString& group : others) {
            ControlObject::set(ConfigKey(group, "sync_enabled"), 1.0);
            ControlObject::set(ConfigKey(group, "play"), 1.0);
        }
        process(20);
        const QString before = leader();
        ControlObject::set(ConfigKey(m_sGroup1, "play"), 0.0);
        std::vector<double> last;
        for (const QString& group : others) {
            last.push_back(group == m_sGroup2
                            ? m_pChannel2->getEngineBuffer()->getPlayPos().value()
                            : m_pChannel3->getEngineBuffer()->getPlayPos().value());
        }
        QString during;
        for (int i = 0; i < 120; ++i) { // the brake lasts 86 buffers
            ProcessBuffer();
            if (i == 10) {
                during = leader();
            }
            for (std::size_t k = 0; k < others.size(); ++k) {
                EngineDeck* pChannel = others[k] == m_sGroup2 ? m_pChannel2 : m_pChannel3;
                EXPECT_NEAR(kFrames, advance(pChannel, &last[k]), 1.0)
                        << others[k].toStdString() << " buffer " << i;
            }
        }
        for (const QString& group : others) {
            EXPECT_NEAR(128.0, ControlObject::get(ConfigKey(group, "bpm")), 1e-6);
        }
        std::printf("VINYLSYNC others %d: leader before %s, during %s, after %s\n",
                static_cast<int>(others.size()),
                qPrintable(before),
                qPrintable(during),
                qPrintable(leader()));
        std::fflush(stdout);
        // The leader changes with PLAY, at once, as without a brake.
        EXPECT_NE(m_sGroup1, during);
        EXPECT_EQ(during, leader());
    }
};

TEST_F(VinylRampSyncTest, ABrakingLeaderHandsOverAtOnceToOneDeck) {
    brakeTheLeader({m_sGroup2});
}

TEST_F(VinylRampSyncTest, ABrakingLeaderHandsOverAtOnceWithTwoDecks) {
    brakeTheLeader({m_sGroup2, m_sGroup3});
}

TEST_F(VinylRampSyncTest, AFollowerStartRampCatchesUpWithoutAJump) {
    ControlObject::set(ConfigKey(m_sGroup2, "sync_leader"), 1.0);
    ControlObject::set(ConfigKey(m_sGroup2, "play"), 1.0);
    ControlObject::set(ConfigKey(m_sGroup1, "vinyl_start_time"), 0.5);
    ControlObject::set(ConfigKey(m_sGroup1, "sync_enabled"), 1.0);
    process(20);
    ControlObject::set(ConfigKey(m_sGroup1, "play"), 1.0);
    ProcessBuffer(); // PLAY: the phase seek of sync, then the ramp
    double last = pos();
    double maxMove = 0.0;
    for (int i = 0; i < 700; ++i) { // 8 s
        const double moved = step();
        EXPECT_GE(moved, 0.0) << "buffer " << i;
        maxMove = std::max(maxMove, moved);
        last = pos();
    }
    Q_UNUSED(last);
    std::printf("VINYLSYNC follower start ramp: largest buffer move %.1f frames, "
                "final phase offset %.4f beat\n",
            maxMove,
            phaseOffset(m_sGroup1, m_sGroup2));
    std::fflush(stdout);
    // No jump: the catch-up never plays more than 10 % fast.
    EXPECT_LT(maxMove, 1.1 * kFrames);
    // And it ends in phase.
    EXPECT_NEAR(0.0, phaseOffset(m_sGroup1, m_sGroup2), 0.01);
    EXPECT_NEAR(128.0, ControlObject::get(ConfigKey(m_sGroup1, "bpm")), 1e-6);
}
// End of AI-generated text.

/// Times 0 must render exactly what Mix Two rendered before the vinyl ramp
/// existed: the hash of a play, pause, play sequence through the real engine.
class VinylRampBitExactTest : public BaseSignalPathTest {
  protected:
    void SetUp() override {
        BaseSignalPathTest::SetUp();
        ASSERT_TRUE(m_dir.isValid());
        const QString path = m_dir.filePath(QStringLiteral("tone.wav"));
        ASSERT_TRUE(writeTone(path));
        loadTrack(m_pMixerDeck1.get(), TrackPointer(Track::newTemporary(path)));
    }
    static bool writeTone(const QString& path) {
        constexpr quint32 kRate = 44100;
        constexpr quint32 frames = kRate * 5;
        QByteArray data;
        auto u32 = [&data](quint32 v) {
            for (int i = 0; i < 4; ++i) {
                data.append(static_cast<char>((v >> (8 * i)) & 0xff));
            }
        };
        auto u16 = [&data](quint16 v) {
            data.append(static_cast<char>(v & 0xff));
            data.append(static_cast<char>(v >> 8));
        };
        data.append("RIFF");
        u32(36 + frames * 4);
        data.append("WAVEfmt ");
        u32(16);
        u16(1);
        u16(2);
        u32(kRate);
        u32(kRate * 4);
        u16(4);
        u16(16);
        data.append("data");
        u32(frames * 4);
        for (quint32 n = 0; n < frames; ++n) {
            const double x = 0.5 * std::sin(2.0 * M_PI * 441.0 * n / kRate);
            const auto s = static_cast<qint16>(std::lround(x * 32767.0));
            u16(static_cast<quint16>(s));
            u16(static_cast<quint16>(s));
        }
        QFile file(path);
        return file.open(QFile::WriteOnly) && file.write(data) == data.size();
    }
    void hashBuffers(int buffers, std::uint64_t* pHash) {
        for (int i = 0; i < buffers; ++i) {
            // Give the reader thread time to deliver, so that the output
            // does not depend on thread timing (or on the tests before).
            QTest::qSleep(5);
            ProcessBuffer();
            const auto buffer = m_pEngineMixer->getMainBuffer().first(kProcessBufferSize);
            for (const CSAMPLE x : buffer) {
                std::uint32_t bits;
                std::memcpy(&bits, &x, sizeof(bits));
                for (int b = 0; b < 4; ++b) {
                    *pHash ^= (bits >> (8 * b)) & 0xff;
                    *pHash *= 1099511628211ull; // FNV-1a
                }
            }
        }
    }
    QTemporaryDir m_dir;
};

TEST_F(VinylRampBitExactTest, TimesZeroRenderAsBefore) {
    setIfExists(ConfigKey(m_sGroup1, "vinyl_brake_time"), 0.0);
    setIfExists(ConfigKey(m_sGroup1, "vinyl_start_time"), 0.0);
    std::uint64_t hash = 14695981039346656037ull;
    QTest::qSleep(50); // the first chunks of the track
    ControlObject::set(ConfigKey(m_sGroup1, "play"), 1.0);
    hashBuffers(30, &hash);
    ControlObject::set(ConfigKey(m_sGroup1, "play"), 0.0);
    hashBuffers(10, &hash);
    ControlObject::set(ConfigKey(m_sGroup1, "play"), 1.0);
    hashBuffers(20, &hash);
    // Recorded with the engine before the vinyl ramp (same build setup).
    constexpr std::uint64_t kHashBefore = 11806466244755644889ull;
    EXPECT_EQ(kHashBefore, hash);
}

} // namespace
// End of AI-generated text.

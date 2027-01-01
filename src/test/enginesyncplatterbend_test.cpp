// AI-generated (Claude Code). Start of AI-generated text.
#include <gtest/gtest.h>

#include <chrono>
#include <cmath>

#include "control/controlobject.h"
#include "engine/sync/enginesync.h"
#include "test/mockedenginebackendtest.h"
#include "track/beats.h"
#include "util/time.h"

namespace {

/// Mix Two: a pitch bend with the untouched platter on a synced follower.
/// rekordbox's behaviour is not known; these tests pin Mix Two's: the tempo
/// goes back to the leader's, and the bent phase offset stays (in Grid Lock
/// there is no pull back to the leader's beat).
class EngineSyncPlatterBendTest : public MockedEngineBackendTest {
  protected:
    EngineSyncPlatterBendTest() {
        mixxx::Time::setTestMode(true);
    }
    ~EngineSyncPlatterBendTest() override {
        mixxx::Time::setTestMode(false);
    }

    static double bufferSeconds() {
        return kProcessBufferSize / 2.0 /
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

    /// The follower's beat distance minus the leader's, in -0.5 .. 0.5.
    double phaseOffset() const {
        double d = ControlObject::get(ConfigKey(m_sGroup1, "beat_distance")) -
                ControlObject::get(ConfigKey(m_sGroup2, "beat_distance"));
        d -= std::round(d);
        return d;
    }

    /// Both decks at 128 BPM, deck 2 the leader, deck 1 a playing follower.
    void playSynced(EngineSync::SyncType type) {
        ControlObject::set(kSyncTypeConfigKey, static_cast<double>(type));
        for (const auto& pTrack : {m_pTrack1, m_pTrack2}) {
            pTrack->trySetBeats(mixxx::Beats::fromConstTempo(pTrack->getSampleRate(),
                    mixxx::audio::kStartFramePos,
                    mixxx::Bpm(128)));
        }
        ControlObject::set(ConfigKey(m_sGroup2, "sync_leader"), 1.0);
        ControlObject::set(ConfigKey(m_sGroup1, "sync_enabled"), 1.0);
        ControlObject::set(ConfigKey(m_sGroup2, "play"), 1.0);
        ControlObject::set(ConfigKey(m_sGroup1, "play"), 1.0);
        process(40);
    }

    /// Bends the follower forward with the untouched platter (speed 2.0 is a
    /// 6 % bend) for `buffers`, then lets the bend time out.
    void bendFollower(int buffers) {
        for (int i = 0; i < buffers; ++i) {
            ControlObject::set(ConfigKey(m_sGroup1, "platter_turn"),
                    2.0 * bufferSeconds() / 1.8);
            ProcessBuffer();
        }
        process(40);
    }

    double bpm(const QString& group) const {
        return ControlObject::get(ConfigKey(group, "bpm"));
    }
};

TEST_F(EngineSyncPlatterBendTest, GridLockFollowerKeepsTheBentPhaseOffset) {
    playSynced(EngineSync::SyncType::GridLock);
    const double before = phaseOffset();
    EXPECT_NEAR(0.0, before, 0.005);
    bendFollower(10);
    EXPECT_NEAR(bpm(m_sGroup2), bpm(m_sGroup1), 1e-6);
    const double bent = phaseOffset();
    // Measured: about 0.0027 beat of the 0.015 beat that the bend played
    // ahead; Grid Lock keeps only part of the bend as the new offset.
    EXPECT_GT(bent - before, 0.001); // the bend moved the follower ahead
    process(40);
    EXPECT_NEAR(bent, phaseOffset(), 0.001); // and it stays there
    EXPECT_DOUBLE_EQ(1.0, ControlObject::get(ConfigKey(m_sGroup1, "sync_enabled")));
}

TEST_F(EngineSyncPlatterBendTest, BpmSyncFollowerKeepsTheTempo) {
    playSynced(EngineSync::SyncType::BpmSync);
    const double before = phaseOffset();
    bendFollower(10);
    EXPECT_NEAR(bpm(m_sGroup2), bpm(m_sGroup1), 1e-6);
    const double bent = phaseOffset();
    EXPECT_GT(bent - before, 0.005);
    process(40);
    EXPECT_NEAR(bent, phaseOffset(), 0.001);
}

} // namespace
// End of AI-generated text.

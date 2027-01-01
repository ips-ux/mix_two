// AI-generated (Claude Code). Start of AI-generated text.
#include <gtest/gtest.h>

#include <chrono>
#include <cmath>

#include "control/controlobject.h"
#include "engine/channels/enginedeck.h"
#include "engine/enginebuffer.h"
#include "test/mockedenginebackendtest.h"
#include "test/signalpathtest.h"
#include "util/time.h"

namespace {

/// Mix Two: slip mode. The background (where the track would be without the
/// scratch, reverse, loop or jump) moves at the live tempo once the deck has
/// played, and follows the play position while the track has not left it.
/// The mocked scaler makes positions exact.
class EngineBufferSlipTest : public MockedEngineBackendTest {
  protected:
    EngineBufferSlipTest() {
        mixxx::Time::setTestMode(true);
    }
    ~EngineBufferSlipTest() override {
        mixxx::Time::setTestMode(false);
    }

    // BaseSignalPathTest processes 1024 samples, 512 stereo frames.
    static constexpr double kFrames = 512.0;

    void ProcessBuffer() {
        const double rate = ControlObject::get(
                ConfigKey(QStringLiteral("[App]"), QStringLiteral("samplerate")));
        mixxx::Time::addTestTime(std::chrono::nanoseconds(
                std::llround(kProcessBufferSize / 2.0 / rate * 1e9)));
        MockedEngineBackendTest::ProcessBuffer();
    }

    void process(int buffers) {
        for (int i = 0; i < buffers; ++i) {
            ProcessBuffer();
        }
    }

    EngineBuffer* buffer() const {
        return m_pChannel1->getEngineBuffer();
    }
    double pos() const {
        return buffer()->getPlayPos().value();
    }
    double slip() const {
        return buffer()->getSlipPos().value();
    }
    void set(const char* name, double value) {
        ControlObject::set(ConfigKey(m_sGroup1, QString::fromLatin1(name)), value);
    }
    double get(const char* name) const {
        return ControlObject::get(ConfigKey(m_sGroup1, QString::fromLatin1(name)));
    }
    void seek(double frame) {
        buffer()->queueNewPlaypos(mixxx::audio::FramePos(frame), EngineBuffer::SEEK_EXACT);
    }
    /// Plays, turns slip mode on and plays on.
    double playInSlip(int buffers) {
        set("play", 1.0);
        process(10);
        set("slip_enabled", 1.0);
        process(buffers);
        return pos();
    }
};

TEST_F(EngineBufferSlipTest, SlipOnRightAfterALoadHasAValidBackground) {
    // The track's first seek comes after slip mode went on.
    m_pTrack1 = m_pMixerDeck1->loadFakeTrack(false, 0.0);
    set("slip_enabled", 1.0);
    set("play", 1.0);
    process(10);
    ASSERT_TRUE(buffer()->getSlipPos().isValid());
    EXPECT_DOUBLE_EQ(pos(), slip());
    set("reverse", 1.0);
    process(5);
    set("reverse", 0.0);
    process(3);
    EXPECT_DOUBLE_EQ(pos(), slip());
}

TEST_F(EngineBufferSlipTest, BackgroundWaitsForPlayAfterAPausedStart) {
    process(2);
    const double start = pos();
    set("slip_enabled", 1.0);
    process(10);
    // Paused: the background does not move.
    EXPECT_DOUBLE_EQ(start, slip());
    set("play", 1.0);
    process(30);
    const double played = pos();
    EXPECT_DOUBLE_EQ(start + 30 * kFrames, played);
    EXPECT_DOUBLE_EQ(played, slip());
    // Reverse leaves the background, which plays on forward.
    set("reverse", 1.0);
    process(20);
    EXPECT_DOUBLE_EQ(played + 20 * kFrames, slip());
    EXPECT_LT(pos(), played);
}

TEST_F(EngineBufferSlipTest, BackgroundFollowsTheLiveTempo) {
    const double before = playInSlip(10);
    set("reverse", 1.0);
    process(10);
    set("rate", 0.5);
    const double ratio = get("rate_ratio");
    ASSERT_GT(std::fabs(ratio - 1.0), 0.01);
    process(10);
    EXPECT_NEAR(before + 10 * kFrames + 10 * kFrames * ratio, slip(), 1e-6);
}

TEST_F(EngineBufferSlipTest, BackgroundIsThePlayPositionUntilTheTrackLeavesIt) {
    playInSlip(10);
    // A tempo change without a deviation cannot make the background drift.
    set("rate", 0.5);
    process(20);
    EXPECT_DOUBLE_EQ(pos(), slip());
}

TEST_F(EngineBufferSlipTest, HotCueJumpKeepsTheBackground) {
    const double before = playInSlip(20);
    seek(before - 20000.0); // as a hot cue does
    process(30);
    EXPECT_DOUBLE_EQ(before + 30 * kFrames, slip());
    EXPECT_NEAR(before - 20000.0 + 29 * kFrames, pos(), kFrames + 1);
}

TEST_F(EngineBufferSlipTest, BeatJumpKeepsTheBackground) {
    m_pTrack1->trySetBpm(120.0);
    const double before = playInSlip(20);
    set("beatjump_4_forward", 1.0);
    set("beatjump_4_forward", 0.0);
    process(10);
    // 4 beats at 120 BPM are 2 s of track.
    EXPECT_GT(pos(), before + 80000.0);
    EXPECT_DOUBLE_EQ(before + 10 * kFrames, slip());
}

TEST_F(EngineBufferSlipTest, SlipPauseKeepsTheBackgroundRunning) {
    const double before = playInSlip(20);
    set("play", 0.0);
    process(30);
    EXPECT_DOUBLE_EQ(before, pos());
    EXPECT_DOUBLE_EQ(before + 30 * kFrames, slip());
}

TEST_F(EngineBufferSlipTest, AJumpOfThePausedDeckStartsTheBackgroundAnew) {
    playInSlip(20);
    set("play", 0.0);
    process(10);
    seek(100000.0); // CUE or a hot cue while paused
    process(5);
    EXPECT_DOUBLE_EQ(100000.0, pos());
    EXPECT_DOUBLE_EQ(100000.0, slip());
    set("play", 1.0);
    process(10);
    EXPECT_DOUBLE_EQ(pos(), slip());
}

TEST_F(EngineBufferSlipTest, SlipOffAfterAReverseReturnsToTheBackground) {
    const double before = playInSlip(20);
    set("reverse", 1.0);
    process(20);
    set("reverse", 0.0);
    set("slip_enabled", 0.0);
    process(1);
    // The return seek plays this buffer from the background.
    EXPECT_NEAR(before + 21 * kFrames, pos(), kFrames + 1);
}

// Slip returns: the track plays on from the background when the deviation
// ends, and slip mode stays on (DDJ-800 manual p.58 to p.61).
class EngineBufferSlipReturnTest : public EngineBufferSlipTest {
  protected:
    enum State { kIdle = 0, kScratch = 1, kSpin = 2, kDisable = 3, kBend = 4 };
    static constexpr double kSecondsPerRevolution = 1.8; // 33 1/3 rpm

    void touch(bool touched) {
        set("platter_touch", touched ? 1.0 : 0.0);
    }
    static double turnAt(double speed) {
        const double bufferSeconds = kFrames /
                ControlObject::get(ConfigKey(QStringLiteral("[App]"),
                        QStringLiteral("samplerate")));
        return speed * bufferSeconds / kSecondsPerRevolution;
    }
    void turnFor(double speed, int buffers) {
        for (int i = 0; i < buffers; ++i) {
            set("platter_turn", turnAt(speed));
            ProcessBuffer();
        }
    }
    int state() const {
        return static_cast<int>(get("platter_state"));
    }
};

TEST_F(EngineBufferSlipReturnTest, ScratchReleaseReturnsToTheBackground) {
    const double before = playInSlip(20);
    touch(true);
    process(20);
    EXPECT_GT(slip() - pos(), 10 * kFrames); // held, the background runs on
    touch(false);
    process(3);
    EXPECT_DOUBLE_EQ(1.0, get("slip_enabled"));
    EXPECT_DOUBLE_EQ(before + 23 * kFrames, slip());
    EXPECT_DOUBLE_EQ(slip(), pos());
}

TEST_F(EngineBufferSlipReturnTest, AfterASpinTheReturnComesWhenTheSpinEnds) {
    playInSlip(20);
    touch(true);
    process(10); // > 60 ms dead zone
    turnFor(2.0, 10);
    touch(false);
    turnFor(2.0, 10);
    ASSERT_EQ(kSpin, state());
    EXPECT_GT(std::fabs(slip() - pos()), kFrames); // spinning: no return yet
    process(10); // the platter stops, the spin ends
    EXPECT_NE(kSpin, state());
    EXPECT_DOUBLE_EQ(slip(), pos());
}

TEST_F(EngineBufferSlipReturnTest, SlipReverseKeepsLatchedSlipOn) {
    const double before = playInSlip(20);
    set("reverseroll", 1.0);
    process(20);
    set("reverseroll", 0.0);
    process(3);
    EXPECT_DOUBLE_EQ(1.0, get("slip_enabled"));
    EXPECT_DOUBLE_EQ(before + 23 * kFrames, slip());
    EXPECT_DOUBLE_EQ(slip(), pos());
}

TEST_F(EngineBufferSlipReturnTest, SlipReverseWithoutSlipTurnsItOffAgain) {
    set("play", 1.0);
    process(20);
    const double before = pos();
    set("reverseroll", 1.0);
    process(20);
    set("reverseroll", 0.0);
    process(1);
    EXPECT_DOUBLE_EQ(0.0, get("slip_enabled"));
    EXPECT_NEAR(before + 21 * kFrames, pos(), kFrames + 1);
}

TEST_F(EngineBufferSlipReturnTest, PlayAfterASlipPauseReturnsToTheBackground) {
    const double before = playInSlip(20);
    set("play", 0.0);
    process(30);
    set("play", 1.0);
    process(1);
    EXPECT_DOUBLE_EQ(before + 31 * kFrames, pos());
    EXPECT_DOUBLE_EQ(slip(), pos());
}

TEST_F(EngineBufferSlipReturnTest, RequestAfterAHotCueReturnsToTheBackground) {
    const double before = playInSlip(20);
    seek(before - 20000.0);
    process(10);
    buffer()->requestSlipReturn();
    process(1);
    EXPECT_DOUBLE_EQ(1.0, get("slip_enabled"));
    EXPECT_DOUBLE_EQ(before + 11 * kFrames, pos());
    EXPECT_DOUBLE_EQ(slip(), pos());
    // Back on the background: the next buffers follow it.
    process(5);
    EXPECT_DOUBLE_EQ(slip(), pos());
}

TEST_F(EngineBufferSlipReturnTest, RequestDoesNothingWhileOnTheBackground) {
    const double before = playInSlip(20);
    buffer()->requestSlipReturn();
    process(1);
    EXPECT_DOUBLE_EQ(before + kFrames, pos());
    EXPECT_DOUBLE_EQ(slip(), pos());
}

// A hot cue pushed and released between two buffers: the jump and the
// return request come together. The return must still come.
TEST_F(EngineBufferSlipReturnTest, RequestWithAJumpInTheSameBufferReturnsInTheNext) {
    const double before = playInSlip(20);
    seek(before - 20000.0);
    buffer()->requestSlipReturn();
    process(1);
    EXPECT_NEAR(before - 20000.0 + kFrames, pos(), 1.0); // the jump played
    process(2);
    EXPECT_DOUBLE_EQ(before + 3 * kFrames, slip());
    EXPECT_DOUBLE_EQ(slip(), pos());
}

TEST_F(EngineBufferSlipReturnTest, AStaleRequestDoesNotUndoALaterJump) {
    playInSlip(20);
    buffer()->requestSlipReturn(); // nothing to return from: dropped
    process(1);
    const double before = pos();
    seek(before - 20000.0);
    process(3);
    EXPECT_NEAR(before - 20000.0 + 3 * kFrames, pos(), 1.0);
}

TEST_F(EngineBufferSlipReturnTest, RequestWithSlipOffIsDropped) {
    set("play", 1.0);
    process(20);
    buffer()->requestSlipReturn();
    process(1);
    set("slip_enabled", 1.0);
    process(1);
    const double before = pos();
    seek(before - 20000.0);
    process(5);
    // The old request must not pull the track back now.
    EXPECT_NEAR(before - 20000.0 + 5 * kFrames, pos(), kFrames + 1);
}

/// Loops need the real read-ahead, so these run through the signal path.
class EngineBufferSlipLoopTest : public SignalPathTest {
  protected:
    void set(const char* name, double value) {
        ControlObject::set(ConfigKey(m_sGroup1, QString::fromLatin1(name)), value);
    }
    double pos() const {
        return m_pChannel1->getEngineBuffer()->getPlayPos().value();
    }
    double slip() const {
        return m_pChannel1->getEngineBuffer()->getSlipPos().value();
    }
    double framesPerBuffer() const {
        // Track frames per output buffer at normal speed.
        return kProcessBufferSize / 2.0 *
                ControlObject::get(ConfigKey(m_sGroup1, QStringLiteral("track_samplerate"))) /
                ControlObject::get(ConfigKey(QStringLiteral("[App]"),
                        QStringLiteral("samplerate")));
    }
    void process(int buffers) {
        for (int i = 0; i < buffers; ++i) {
            ProcessBuffer();
        }
    }
    /// A loop of `frames` from just before the play position.
    void loopHere(double frames) {
        const double start = pos() - 256.0;
        set("loop_start_position", start * 2.0);
        set("loop_end_position", (start + frames) * 2.0);
        set("reloop_toggle", 1.0);
        set("reloop_toggle", 0.0);
        m_loopStart = start;
        m_loopEnd = start + frames;
    }
    double m_loopStart = 0.0;
    double m_loopEnd = 0.0;
};

TEST_F(EngineBufferSlipLoopTest, LoopMadeInSlipKeepsTheBackground) {
    set("play", 1.0);
    process(10);
    set("slip_enabled", 1.0);
    process(10);
    loopHere(8192.0);
    const double before = slip();
    process(60); // about 30000 frames: several loop passes
    EXPECT_GE(pos(), m_loopStart - 1.0);
    EXPECT_LT(pos(), m_loopEnd + 1.0);
    EXPECT_NEAR(before + 60 * framesPerBuffer(), slip(), framesPerBuffer() + 2.0);
    // Slip off: on from the background.
    set("slip_enabled", 0.0);
    process(1);
    EXPECT_GT(pos(), m_loopEnd);
}

TEST_F(EngineBufferSlipLoopTest, LoopOnBeforeSlipLoopsTheBackgroundToo) {
    set("play", 1.0);
    process(10);
    loopHere(8192.0);
    process(2);
    set("slip_enabled", 1.0);
    process(2);
    set("reverse", 1.0);
    process(60);
    EXPECT_GE(slip(), m_loopStart - 1.0);
    EXPECT_LT(slip(), m_loopEnd + 1.0);
}

} // namespace
// End of AI-generated text.

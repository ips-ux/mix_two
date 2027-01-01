// AI-generated (Claude Code). Start of AI-generated text.
// Tests for the slip return of hot cues, loops and loop rolls: with slip mode
// on, the release of a hot cue pad, a loop exit and the release of a loop
// roll go back to the position that played on in the background (DDJ-800
// manual p.58). Slip mode stays on. Every press and release comes at least
// one buffer after the one before it.

#include <gtest/gtest.h>

#include "control/controlproxy.h"
#include "engine/controls/cuecontrol.h"
#include "test/signalpathtest.h"

namespace {

// Frames per ProcessBuffer() (stereo).
constexpr double kBufferFrames = 512;
constexpr double kTolerance = 2;

class SlipReturnTest : public BaseSignalPathTest {
  protected:
    void SetUp() override {
        BaseSignalPathTest::SetUp();
        const QString location = getTestDir().filePath(QStringLiteral("sine-30.wav"));
        m_pTrack = Track::newTemporary(mixxx::FileAccess(mixxx::FileInfo(location)));
        m_pTrack->setAudioProperties(mixxx::audio::ChannelCount(2),
                mixxx::audio::SampleRate(44100),
                mixxx::audio::Bitrate(),
                mixxx::Duration::fromSeconds(180));
        m_pTrack->trySetBpm(120.0);
        m_beat = 60.0 / 120.0 * 44100;
        // A saved loop on hot cue 3 from beat 2 to beat 3.
        m_pTrack->createAndAddCue(mixxx::CueType::Loop,
                2,
                mixxx::audio::FramePos(2 * m_beat),
                mixxx::audio::FramePos(3 * m_beat));
        loadTrack(m_pMixerDeck1.get(), m_pTrack);
        ProcessBuffer();
        set("quantize", 0);
        // Hot cue 1 at beat 2, hot cue 2 at beat 4.
        goTo(2 * m_beat);
        push("hotcue_1_set");
        goTo(4 * m_beat);
        push("hotcue_2_set");
        goTo(8 * m_beat);
        m_start = playPos();
        m_played = 0;
    }

    static double get(const char* item) {
        return ControlObject::get(ConfigKey(m_sGroup1, QString::fromLatin1(item)));
    }
    static void set(const char* item, double value) {
        ControlObject::set(ConfigKey(m_sGroup1, QString::fromLatin1(item)), value);
    }
    static void push(const char* item) {
        set(item, 1);
        set(item, 0);
    }

    void goTo(double frames) {
        m_pChannel1->getEngineBuffer()->queueNewPlaypos(
                mixxx::audio::FramePos(frames), EngineBuffer::SEEK_STANDARD);
        ProcessBuffer();
    }

    double playPos() {
        return m_pChannel1->getEngineBuffer()->getPlayPos().value();
    }

    /// Plays n buffers; counts them while the deck plays.
    void play(int n) {
        for (int i = 0; i < n; ++i) {
            ProcessBuffer();
            if (get("play") > 0) {
                m_played += kBufferFrames;
            }
        }
    }

    /// The background: where normal playback is now.
    double background() const {
        return m_start + m_played;
    }

    void startSlipPlay() {
        set("slip_enabled", 1);
        set("play", 1);
        play(4);
    }

    TrackPointer m_pTrack;
    double m_beat = 0;
    double m_start = 0;
    double m_played = 0;
};

TEST_F(SlipReturnTest, HotcueReleaseReturnsToBackground) {
    startSlipPlay();
    set("hotcue_1_activate", 1);
    play(6);
    EXPECT_NEAR(2 * m_beat + 6 * kBufferFrames, playPos(), kTolerance);
    set("hotcue_1_activate", 0);
    play(1);
    EXPECT_NEAR(background(), playPos(), kTolerance);
    EXPECT_DOUBLE_EQ(1.0, get("slip_enabled"));
    play(2);
    EXPECT_NEAR(background(), playPos(), kTolerance);
}

// A very fast tap: the press and the release come between two buffers.
TEST_F(SlipReturnTest, PressAndReleaseInOneBuffer) {
    startSlipPlay();
    push("hotcue_1_activate");
    play(3);
    EXPECT_NEAR(background(), playPos(), kTolerance);
    EXPECT_DOUBLE_EQ(1.0, get("slip_enabled"));
}

TEST_F(SlipReturnTest, HotcueReleaseWithoutSlipStaysAtHotcue) {
    set("play", 1);
    play(4);
    set("hotcue_1_activate", 1);
    play(6);
    set("hotcue_1_activate", 0);
    play(1);
    EXPECT_NEAR(2 * m_beat + 7 * kBufferFrames, playPos(), kTolerance);
}

TEST_F(SlipReturnTest, PausedPressIsGatePreview) {
    set("slip_enabled", 1);
    set("hotcue_1_activate", 1);
    play(4);
    EXPECT_DOUBLE_EQ(1.0, get("play"));
    set("hotcue_1_activate", 0);
    play(1);
    EXPECT_DOUBLE_EQ(0.0, get("play"));
    EXPECT_NEAR(2 * m_beat, playPos(), kTolerance);
}

TEST_F(SlipReturnTest, TwoHotcuesReleaseLastPressedFirst) {
    startSlipPlay();
    set("hotcue_1_activate", 1);
    play(3);
    set("hotcue_2_activate", 1);
    play(3);
    set("hotcue_2_activate", 0);
    play(2);
    // A pad is still held: no return, hot cue 2 plays on.
    EXPECT_NEAR(4 * m_beat + 5 * kBufferFrames, playPos(), kTolerance);
    set("hotcue_1_activate", 0);
    play(1);
    EXPECT_NEAR(background(), playPos(), kTolerance);
    EXPECT_DOUBLE_EQ(1.0, get("slip_enabled"));
}

TEST_F(SlipReturnTest, TwoHotcuesReleaseFirstPressedFirst) {
    startSlipPlay();
    set("hotcue_1_activate", 1);
    play(3);
    set("hotcue_2_activate", 1);
    play(3);
    set("hotcue_1_activate", 0);
    play(2);
    EXPECT_NEAR(4 * m_beat + 5 * kBufferFrames, playPos(), kTolerance);
    set("hotcue_2_activate", 0);
    play(1);
    EXPECT_NEAR(background(), playPos(), kTolerance);
}

TEST_F(SlipReturnTest, HotcueDuringSlipLoopReturns) {
    startSlipPlay();
    set("beatloop_size", 0.125);
    push("beatloop_activate");
    play(8);
    ASSERT_DOUBLE_EQ(1.0, get("loop_enabled"));
    set("hotcue_1_activate", 1);
    play(3);
    set("hotcue_1_activate", 0);
    play(1);
    EXPECT_NEAR(background(), playPos(), kTolerance);
    EXPECT_DOUBLE_EQ(1.0, get("slip_enabled"));
}

TEST_F(SlipReturnTest, SavedLoopHotcueReleaseReturns) {
    startSlipPlay();
    set("hotcue_3_activate", 1);
    play(6);
    EXPECT_DOUBLE_EQ(1.0, get("loop_enabled"));
    EXPECT_GE(playPos(), 2 * m_beat);
    EXPECT_LT(playPos(), 3 * m_beat);
    set("hotcue_3_activate", 0);
    play(1);
    EXPECT_NEAR(background(), playPos(), kTolerance);
    EXPECT_DOUBLE_EQ(0.0, get("loop_enabled"));
    EXPECT_DOUBLE_EQ(1.0, get("slip_enabled"));
}

class SlipLoopExitTest : public SlipReturnTest,
                         public ::testing::WithParamInterface<const char*> {};

TEST_P(SlipLoopExitTest, LoopExitReturnsToBackground) {
    startSlipPlay();
    set("beatloop_size", 0.125);
    push("beatloop_activate");
    play(8);
    ASSERT_DOUBLE_EQ(1.0, get("loop_enabled"));
    const QString exit = QString::fromLatin1(GetParam());
    if (exit == QStringLiteral("loop_enabled")) {
        set("loop_enabled", 0);
    } else {
        push(GetParam());
    }
    play(1);
    EXPECT_DOUBLE_EQ(0.0, get("loop_enabled"));
    EXPECT_NEAR(background(), playPos(), kTolerance);
    EXPECT_DOUBLE_EQ(1.0, get("slip_enabled"));
}

INSTANTIATE_TEST_SUITE_P(SlipLoopExits,
        SlipLoopExitTest,
        ::testing::Values("loop_exit",
                "reloop_toggle",
                "beatloop_activate",
                "beatloop_0.125_toggle",
                "loop_enabled"));

TEST_F(SlipReturnTest, LoopExitWithoutSlipPlaysOn) {
    set("play", 1);
    play(4);
    set("beatloop_size", 0.125);
    push("beatloop_activate");
    play(8);
    const double loopEnd = mixxx::audio::FramePos::fromEngineSamplePos(
            get("loop_end_position"))
                                   .value();
    push("loop_exit");
    play(1);
    EXPECT_DOUBLE_EQ(0.0, get("loop_enabled"));
    EXPECT_LT(playPos(), loopEnd + 2 * kBufferFrames);
}

TEST_F(SlipReturnTest, LoopMadeBeforeSlipDoesNotReturn) {
    set("play", 1);
    play(4);
    set("beatloop_size", 0.125);
    push("beatloop_activate");
    play(2);
    const double loopStart = mixxx::audio::FramePos::fromEngineSamplePos(
            get("loop_start_position"))
                                     .value();
    const double loopEnd = mixxx::audio::FramePos::fromEngineSamplePos(
            get("loop_end_position"))
                                   .value();
    set("slip_enabled", 1);
    play(8);
    push("loop_exit");
    play(1);
    EXPECT_GE(playPos(), loopStart);
    EXPECT_LT(playPos(), loopEnd + 2 * kBufferFrames);
    EXPECT_DOUBLE_EQ(1.0, get("slip_enabled"));
}

TEST_F(SlipReturnTest, RollReleaseWithSlipOnReturnsAndKeepsSlip) {
    startSlipPlay();
    set("beatlooproll_0.125_activate", 1);
    play(8);
    set("beatlooproll_0.125_activate", 0);
    play(1);
    EXPECT_NEAR(background(), playPos(), kTolerance);
    EXPECT_DOUBLE_EQ(1.0, get("slip_enabled"));
    EXPECT_DOUBLE_EQ(0.0, get("loop_enabled"));
}

TEST_F(SlipReturnTest, RollButtonReleaseWithSlipOnReturnsAndKeepsSlip) {
    startSlipPlay();
    set("beatloop_size", 0.125);
    set("beatlooproll_activate", 1);
    play(8);
    set("beatlooproll_activate", 0);
    play(1);
    EXPECT_NEAR(background(), playPos(), kTolerance);
    EXPECT_DOUBLE_EQ(1.0, get("slip_enabled"));
}

TEST_F(SlipReturnTest, RollReleaseWithSlipOffKeepsTodaysBehaviour) {
    set("play", 1);
    play(4);
    set("beatlooproll_0.125_activate", 1);
    play(8);
    EXPECT_DOUBLE_EQ(1.0, get("slip_enabled"));
    set("beatlooproll_0.125_activate", 0);
    play(1);
    EXPECT_DOUBLE_EQ(0.0, get("slip_enabled"));
    EXPECT_NEAR(background(), playPos(), kTolerance);
}

} // namespace
// End of AI-generated text.

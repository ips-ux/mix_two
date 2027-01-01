// AI-generated (Claude Code). Start of AI-generated text.
// Tests for [ChannelN],quantize_beats: the beat value (1/8, 1/4, 1/2 or 1
// beat) that quantized cue, hot cue and loop actions snap to.
// End of AI-generated text.

#include <gtest/gtest.h>

#include "control/controlproxy.h"
#include "engine/controls/cuecontrol.h"
#include "engine/controls/quantizecontrol.h"
#include "mixer/loadsettingscontrols.h"
#include "test/signalpathtest.h"

namespace {

mixxx::audio::FrameDiff_t beatLengthFrames(TrackPointer pTrack) {
    return (60.0 / pTrack->getBpm()) * pTrack->getSampleRate();
}

} // namespace

class QuantizeBeatsTest : public BaseSignalPathTest {
  protected:
    void SetUp() override {
        BaseSignalPathTest::SetUp();
        m_pQuantizeEnabled = std::make_unique<ControlProxy>(m_sGroup1, "quantize");
        // AllowMissingOrInvalid: a missing control fails the test, not the run.
        m_pQuantizeBeats = std::make_unique<ControlProxy>(m_sGroup1,
                "quantize_beats",
                nullptr,
                ControlFlag::AllowMissingOrInvalid);
        m_pQuantizeBeatsCycle = std::make_unique<ControlProxy>(m_sGroup1,
                "quantize_beats_cycle",
                nullptr,
                ControlFlag::AllowMissingOrInvalid);
        m_pClosestBeat = std::make_unique<ControlProxy>(m_sGroup1, "beat_closest");
        m_pPrevBeat = std::make_unique<ControlProxy>(m_sGroup1, "beat_prev");
        m_pNextBeat = std::make_unique<ControlProxy>(m_sGroup1, "beat_next");
        m_pHotcue1Set = std::make_unique<ControlProxy>(m_sGroup1, "hotcue_1_set");
        m_pHotcue1Position = std::make_unique<ControlProxy>(m_sGroup1, "hotcue_1_position");
        m_pLoopIn = std::make_unique<ControlProxy>(m_sGroup1, "loop_in");
        m_pLoopStartPosition = std::make_unique<ControlProxy>(
                m_sGroup1, "loop_start_position");
        m_pBeatloopSize = std::make_unique<ControlProxy>(m_sGroup1, "beatloop_size");
        m_pBeatloopActivate = std::make_unique<ControlProxy>(m_sGroup1, "beatloop_activate");
    }

    TrackPointer loadTestTrackWithBpm(double bpm) {
        const QString location = getTestDir().filePath(QStringLiteral("sine-30.wav"));
        TrackPointer pTrack = Track::newTemporary(
                mixxx::FileAccess(mixxx::FileInfo(location)));
        pTrack->setAudioProperties(
                mixxx::audio::ChannelCount(2),
                mixxx::audio::SampleRate(44100),
                mixxx::audio::Bitrate(),
                mixxx::Duration::fromSeconds(180));
        pTrack->trySetBpm(bpm);
        BaseSignalPathTest::loadTrack(m_pMixerDeck1.get(), pTrack);
        ProcessBuffer();
        return pTrack;
    }

    void setCurrentFramePosition(mixxx::audio::FramePos position) {
        m_pChannel1->getEngineBuffer()->queueNewPlaypos(position, EngineBuffer::SEEK_STANDARD);
        ProcessBuffer();
    }

    std::unique_ptr<ControlProxy> m_pQuantizeEnabled;
    std::unique_ptr<ControlProxy> m_pQuantizeBeats;
    std::unique_ptr<ControlProxy> m_pQuantizeBeatsCycle;
    std::unique_ptr<ControlProxy> m_pClosestBeat;
    std::unique_ptr<ControlProxy> m_pPrevBeat;
    std::unique_ptr<ControlProxy> m_pNextBeat;
    std::unique_ptr<ControlProxy> m_pHotcue1Set;
    std::unique_ptr<ControlProxy> m_pHotcue1Position;
    std::unique_ptr<ControlProxy> m_pLoopIn;
    std::unique_ptr<ControlProxy> m_pLoopStartPosition;
    std::unique_ptr<ControlProxy> m_pBeatloopSize;
    std::unique_ptr<ControlProxy> m_pBeatloopActivate;
};

TEST_F(QuantizeBeatsTest, DefaultIsWholeBeat) {
    ASSERT_TRUE(m_pQuantizeBeats->valid());
    EXPECT_DOUBLE_EQ(1.0, m_pQuantizeBeats->get());

    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pQuantizeEnabled->set(1);
    setCurrentFramePosition(mixxx::audio::FramePos(8.3 * beat));

    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(8 * beat), m_pClosestBeat);
}

TEST_F(QuantizeBeatsTest, QuarterSnapsToSubdivision) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pQuantizeEnabled->set(1);
    m_pQuantizeBeats->set(0.25);
    EXPECT_DOUBLE_EQ(0.25, m_pQuantizeBeats->get());
    setCurrentFramePosition(mixxx::audio::FramePos(8.3 * beat));

    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(8.25 * beat), m_pClosestBeat);
    // beat_prev and beat_next stay whole beats.
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(8 * beat), m_pPrevBeat);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(9 * beat), m_pNextBeat);

    // A quantized hot cue snaps to the subdivision too.
    m_pHotcue1Set->set(1);
    m_pHotcue1Set->set(0);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(8.25 * beat), m_pHotcue1Position);
}

TEST_F(QuantizeBeatsTest, NoEffectWhenQuantizeOff) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pQuantizeEnabled->set(0);
    m_pQuantizeBeats->set(0.25);
    const auto position = mixxx::audio::FramePos(8.3 * beat);
    setCurrentFramePosition(position);

    m_pHotcue1Set->set(1);
    m_pHotcue1Set->set(0);
    EXPECT_FRAMEPOS_EQ_CONTROL(position, m_pHotcue1Position);

    m_pLoopIn->set(1);
    m_pLoopIn->set(0);
    ProcessBuffer();
    EXPECT_FRAMEPOS_EQ_CONTROL(position, m_pLoopStartPosition);
}

TEST_F(QuantizeBeatsTest, InvalidValueIgnored) {
    m_pQuantizeBeats->set(0.5);
    EXPECT_DOUBLE_EQ(0.5, m_pQuantizeBeats->get());
    m_pQuantizeBeats->set(0.3);
    EXPECT_DOUBLE_EQ(0.5, m_pQuantizeBeats->get());
    m_pQuantizeBeats->set(0.0);
    EXPECT_DOUBLE_EQ(0.5, m_pQuantizeBeats->get());
    m_pQuantizeBeats->set(2.0);
    EXPECT_DOUBLE_EQ(0.5, m_pQuantizeBeats->get());
}

TEST_F(QuantizeBeatsTest, LoopInSnapsToSubdivision) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pQuantizeEnabled->set(1);
    m_pQuantizeBeats->set(0.5);
    setCurrentFramePosition(mixxx::audio::FramePos(8.3 * beat));

    m_pLoopIn->set(1);
    m_pLoopIn->set(0);
    ProcessBuffer();
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(8.5 * beat), m_pLoopStartPosition);
}

TEST_F(QuantizeBeatsTest, BeatloopStartsOnSubdivision) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pQuantizeEnabled->set(1);
    m_pQuantizeBeats->set(0.125);
    setCurrentFramePosition(mixxx::audio::FramePos(8.3 * beat));

    m_pBeatloopSize->set(4);
    m_pBeatloopActivate->set(1);
    m_pBeatloopActivate->set(0);
    ProcessBuffer();
    // 8.3 beats: the closest 1/8 point is 8.25 beats.
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(8.25 * beat), m_pLoopStartPosition);
}

TEST_F(QuantizeBeatsTest, CycleGoesThroughTheValues) {
    EXPECT_DOUBLE_EQ(1.0, m_pQuantizeBeats->get());
    const double expected[] = {0.125, 0.25, 0.5, 1.0, 0.125};
    for (double value : expected) {
        m_pQuantizeBeatsCycle->set(1);
        m_pQuantizeBeatsCycle->set(0);
        EXPECT_DOUBLE_EQ(value, m_pQuantizeBeats->get());
    }
}

TEST(QuantizeSubdivisionTest, HelperRoundsToStep) {
    using mixxx::audio::FramePos;
    const FramePos prev(1000);
    const FramePos next(2000);
    EXPECT_DOUBLE_EQ(1000.0, quantizeSubdivided(prev, next, FramePos(1400), 1.0).value());
    EXPECT_DOUBLE_EQ(2000.0, quantizeSubdivided(prev, next, FramePos(1600), 1.0).value());
    EXPECT_DOUBLE_EQ(1250.0, quantizeSubdivided(prev, next, FramePos(1300), 0.25).value());
    EXPECT_DOUBLE_EQ(1375.0, quantizeSubdivided(prev, next, FramePos(1400), 0.125).value());
    EXPECT_DOUBLE_EQ(2000.0, quantizeSubdivided(prev, next, FramePos(1900), 0.5).value());
}

// AI-generated (Claude Code). Start of AI-generated text.
// Tests for the rekordbox Quantize settings: Mode (SNAP or wait for the next
// beat), Type (HOT CUE, LOOP) and Q on all decks together.

class QuantizeModeTest : public QuantizeBeatsTest {
  protected:
    void SetUp() override {
        QuantizeBeatsTest::SetUp();
        m_pLoadSettings = std::make_unique<LoadSettingsControls>(config());
        m_pSnap = std::make_unique<ControlProxy>(QStringLiteral("[App]"),
                QStringLiteral("quantize_snap"),
                nullptr,
                ControlFlag::AllowMissingOrInvalid);
        m_pHotcueType = std::make_unique<ControlProxy>(QStringLiteral("[App]"),
                QStringLiteral("quantize_hotcue"),
                nullptr,
                ControlFlag::AllowMissingOrInvalid);
        m_pLoopType = std::make_unique<ControlProxy>(QStringLiteral("[App]"),
                QStringLiteral("quantize_loop"),
                nullptr,
                ControlFlag::AllowMissingOrInvalid);
        m_pAllDecks = std::make_unique<ControlProxy>(QStringLiteral("[App]"),
                QStringLiteral("quantize_all_decks"),
                nullptr,
                ControlFlag::AllowMissingOrInvalid);
        m_pPlay = std::make_unique<ControlProxy>(m_sGroup1, "play");
        m_pHotcue1Activate = std::make_unique<ControlProxy>(m_sGroup1, "hotcue_1_activate");
        m_pHotcue2Set = std::make_unique<ControlProxy>(m_sGroup1, "hotcue_2_set");
        m_pHotcue2Activate = std::make_unique<ControlProxy>(m_sGroup1, "hotcue_2_activate");
        m_pHotcue1Goto = std::make_unique<ControlProxy>(m_sGroup1, "hotcue_1_goto");
    }

    void TearDown() override {
        m_pLoadSettings.reset();
        QuantizeBeatsTest::TearDown();
    }

    double playPosFrames() {
        return m_pChannel1->getEngineBuffer()->getPlayPos().value();
    }

    /// Sets hot cue 1 at beat 2 and, optionally, hot cue 2 at beat 4
    /// (quantize on), then goes to 8.3 beats.
    void setHotcuesAndGoTo(double beat, bool second = false) {
        m_pQuantizeEnabled->set(1);
        setCurrentFramePosition(mixxx::audio::FramePos(2 * beat));
        m_pHotcue1Set->set(1);
        m_pHotcue1Set->set(0);
        if (second) {
            setCurrentFramePosition(mixxx::audio::FramePos(4 * beat));
            m_pHotcue2Set->set(1);
            m_pHotcue2Set->set(0);
        }
        setCurrentFramePosition(mixxx::audio::FramePos(8.3 * beat));
    }

    /// Plays buffers until at least the given number of frames have played.
    double playFrames(double frames) {
        double played = 0;
        while (played < frames) {
            ProcessBuffer();
            played += kProcessBufferSize / 2;
        }
        return played;
    }

    std::unique_ptr<LoadSettingsControls> m_pLoadSettings;
    std::unique_ptr<ControlProxy> m_pSnap;
    std::unique_ptr<ControlProxy> m_pHotcueType;
    std::unique_ptr<ControlProxy> m_pLoopType;
    std::unique_ptr<ControlProxy> m_pAllDecks;
    std::unique_ptr<ControlProxy> m_pPlay;
    std::unique_ptr<ControlProxy> m_pHotcue1Activate;
    std::unique_ptr<ControlProxy> m_pHotcue2Set;
    std::unique_ptr<ControlProxy> m_pHotcue2Activate;
    std::unique_ptr<ControlProxy> m_pHotcue1Goto;
};

TEST_F(QuantizeModeTest, SettingsDefaultKeepTodaysBehaviour) {
    ASSERT_TRUE(m_pSnap->valid());
    ASSERT_TRUE(m_pHotcueType->valid());
    ASSERT_TRUE(m_pLoopType->valid());
    ASSERT_TRUE(m_pAllDecks->valid());
    EXPECT_DOUBLE_EQ(1.0, m_pSnap->get());
    EXPECT_DOUBLE_EQ(1.0, m_pHotcueType->get());
    EXPECT_DOUBLE_EQ(1.0, m_pLoopType->get());
    EXPECT_DOUBLE_EQ(0.0, m_pAllDecks->get());
}

class QuantizeSettingsSavedTest : public MixxxTest {};

TEST_F(QuantizeSettingsSavedTest, SettingsLoadSavedValues) {
    config()->setValue(ConfigKey("[App]", "quantize_snap"), 0);
    config()->setValue(ConfigKey("[App]", "quantize_all_decks"), 1);
    LoadSettingsControls loadSettings(config());
    EXPECT_DOUBLE_EQ(0.0, ControlObject::get(ConfigKey("[App]", "quantize_snap")));
    EXPECT_DOUBLE_EQ(1.0, ControlObject::get(ConfigKey("[App]", "quantize_all_decks")));
    EXPECT_DOUBLE_EQ(1.0, ControlObject::get(ConfigKey("[App]", "quantize_hotcue")));
    EXPECT_DOUBLE_EQ(1.0, ControlObject::get(ConfigKey("[App]", "quantize_loop")));
}

TEST_F(QuantizeModeTest, HotcueTypeOffSetsUnsnapped) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pQuantizeEnabled->set(1);
    m_pHotcueType->set(0);
    const auto position = mixxx::audio::FramePos(8.3 * beat);
    setCurrentFramePosition(position);
    m_pHotcue1Set->set(1);
    m_pHotcue1Set->set(0);
    EXPECT_FRAMEPOS_EQ_CONTROL(position, m_pHotcue1Position);
    // Loops still snap.
    m_pLoopIn->set(1);
    m_pLoopIn->set(0);
    ProcessBuffer();
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(8 * beat), m_pLoopStartPosition);
}

TEST_F(QuantizeModeTest, LoopTypeOffLoopsUnsnapped) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pQuantizeEnabled->set(1);
    m_pLoopType->set(0);
    const auto position = mixxx::audio::FramePos(8.3 * beat);
    setCurrentFramePosition(position);
    m_pLoopIn->set(1);
    m_pLoopIn->set(0);
    ProcessBuffer();
    EXPECT_FRAMEPOS_EQ_CONTROL(position, m_pLoopStartPosition);
    // Hot cues still snap.
    m_pHotcue1Set->set(1);
    m_pHotcue1Set->set(0);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(8 * beat), m_pHotcue1Position);
}

TEST_F(QuantizeModeTest, SnapCallsAtOnce) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    setHotcuesAndGoTo(beat);
    m_pPlay->set(1);
    ProcessBuffer();
    m_pHotcue1Activate->set(1);
    m_pHotcue1Activate->set(0);
    ProcessBuffer();
    // The jump is done at once: the deck plays near beat 2, not near beat 8.
    EXPECT_LT(playPosFrames(), 3 * beat);
}

TEST_F(QuantizeModeTest, WaitCallsAtNextBeat) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pSnap->set(0);
    setHotcuesAndGoTo(beat);
    m_pPlay->set(1);
    m_pHotcue1Activate->set(1);
    m_pHotcue1Activate->set(0);
    const double start = 8.3 * beat;
    // Before the next beat (9) the deck plays on.
    double played = playFrames(0.5 * beat);
    EXPECT_NEAR(start + played, playPosFrames(), 2.0);
    // After beat 9 the deck plays from the hot cue, in phase.
    played = played + playFrames(0.5 * beat);
    EXPECT_NEAR(2 * beat + (start + played - 9 * beat), playPosFrames(), 2.0);
}

TEST_F(QuantizeModeTest, WaitUsesBeatValue) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pSnap->set(0);
    setHotcuesAndGoTo(beat);
    m_pQuantizeBeats->set(0.25);
    m_pPlay->set(1);
    m_pHotcue1Activate->set(1);
    m_pHotcue1Activate->set(0);
    const double start = 8.3 * beat;
    // The next 1/4 beat point is 8.5 beats.
    const double played = playFrames(0.3 * beat);
    EXPECT_NEAR(2 * beat + (start + played - 8.5 * beat), playPosFrames(), 2.0);
}

TEST_F(QuantizeModeTest, WaitSecondPressReplaces) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pSnap->set(0);
    setHotcuesAndGoTo(beat, true);
    m_pPlay->set(1);
    m_pHotcue1Activate->set(1);
    m_pHotcue1Activate->set(0);
    m_pHotcue2Activate->set(1);
    m_pHotcue2Activate->set(0);
    const double start = 8.3 * beat;
    const double played = playFrames(0.9 * beat);
    EXPECT_NEAR(4 * beat + (start + played - 9 * beat), playPosFrames(), 2.0);
}

TEST_F(QuantizeModeTest, WaitClearedBySeek) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pSnap->set(0);
    setHotcuesAndGoTo(beat);
    m_pPlay->set(1);
    m_pHotcue1Activate->set(1);
    m_pHotcue1Activate->set(0);
    setCurrentFramePosition(mixxx::audio::FramePos(20.3 * beat));
    const double before = playPosFrames();
    const double played = playFrames(1.0 * beat);
    EXPECT_NEAR(before + played, playPosFrames(), 2.0);
}

TEST_F(QuantizeModeTest, WaitPausedCallsAtOnce) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pSnap->set(0);
    setHotcuesAndGoTo(beat);
    m_pHotcue1Goto->set(1);
    m_pHotcue1Goto->set(0);
    ProcessBuffer();
    EXPECT_NEAR(2 * beat, playPosFrames(), 2.0);
}

TEST_F(QuantizeModeTest, WaitBeatloopStartsAtNextBeat) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pQuantizeEnabled->set(1);
    m_pSnap->set(0);
    setCurrentFramePosition(mixxx::audio::FramePos(8.3 * beat));
    m_pBeatloopSize->set(4);
    // Wait mode applies while the deck plays.
    m_pPlay->set(1);
    m_pBeatloopActivate->set(1);
    m_pBeatloopActivate->set(0);
    ProcessBuffer();
    // SNAP would start at the closest beat (8); wait mode at the next one.
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(9 * beat), m_pLoopStartPosition);
}

TEST_F(QuantizeModeTest, WaitSavedLoopHotcueJumpsAtNextBeat) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    pTrack->createAndAddCue(mixxx::CueType::Loop,
            2,
            mixxx::audio::FramePos(2 * beat),
            mixxx::audio::FramePos(3 * beat));
    ProcessBuffer();
    m_pQuantizeEnabled->set(1);
    m_pSnap->set(0);
    setCurrentFramePosition(mixxx::audio::FramePos(8.3 * beat));
    m_pPlay->set(1);
    ControlProxy hotcue3(m_sGroup1, "hotcue_3_activate");
    hotcue3.set(1);
    hotcue3.set(0);
    const double start = 8.3 * beat;
    double played = playFrames(0.5 * beat);
    EXPECT_NEAR(start + played, playPosFrames(), 2.0);
    played += playFrames(0.4 * beat);
    EXPECT_NEAR(2 * beat + (start + played - 9 * beat), playPosFrames(), 2.0);
    EXPECT_DOUBLE_EQ(1.0, ControlObject::get(ConfigKey(m_sGroup1, "loop_enabled")));
}

TEST_F(QuantizeModeTest, WaitReloopJumpsAtNextBeat) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pQuantizeEnabled->set(1);
    setCurrentFramePosition(mixxx::audio::FramePos(2 * beat));
    m_pBeatloopSize->set(1);
    m_pBeatloopActivate->set(1);
    m_pBeatloopActivate->set(0);
    ControlProxy loopExit(m_sGroup1, "loop_exit");
    loopExit.set(1);
    loopExit.set(0);
    ControlProxy loopEnabled(m_sGroup1, "loop_enabled");
    ASSERT_DOUBLE_EQ(0.0, loopEnabled.get());
    m_pSnap->set(0);
    setCurrentFramePosition(mixxx::audio::FramePos(8.3 * beat));
    m_pPlay->set(1);
    ControlProxy reloop(m_sGroup1, "reloop_toggle");
    reloop.set(1);
    reloop.set(0);
    EXPECT_DOUBLE_EQ(1.0, loopEnabled.get());
    const double start = 8.3 * beat;
    double played = playFrames(0.5 * beat);
    EXPECT_NEAR(start + played, playPosFrames(), 2.0);
    played += playFrames(0.4 * beat);
    EXPECT_NEAR(2 * beat + (start + played - 9 * beat), playPosFrames(), 2.0);
}

TEST_F(QuantizeModeTest, WaitReloopCancelledByLoopExit) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pQuantizeEnabled->set(1);
    setCurrentFramePosition(mixxx::audio::FramePos(2 * beat));
    m_pBeatloopSize->set(1);
    m_pBeatloopActivate->set(1);
    m_pBeatloopActivate->set(0);
    ControlProxy loopExit(m_sGroup1, "loop_exit");
    loopExit.set(1);
    loopExit.set(0);
    m_pSnap->set(0);
    setCurrentFramePosition(mixxx::audio::FramePos(8.3 * beat));
    m_pPlay->set(1);
    ControlProxy reloop(m_sGroup1, "reloop_toggle");
    reloop.set(1);
    reloop.set(0);
    playFrames(0.2 * beat);
    loopExit.set(1);
    loopExit.set(0);
    const double before = playPosFrames();
    const double played = playFrames(1.0 * beat);
    EXPECT_NEAR(before + played, playPosFrames(), 2.0);
}

TEST_F(QuantizeModeTest, SnapReloopJumpsAtOnce) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    m_pQuantizeEnabled->set(1);
    setCurrentFramePosition(mixxx::audio::FramePos(2 * beat));
    m_pBeatloopSize->set(1);
    m_pBeatloopActivate->set(1);
    m_pBeatloopActivate->set(0);
    ControlProxy loopExit(m_sGroup1, "loop_exit");
    loopExit.set(1);
    loopExit.set(0);
    setCurrentFramePosition(mixxx::audio::FramePos(8.3 * beat));
    m_pPlay->set(1);
    ControlProxy reloop(m_sGroup1, "reloop_toggle");
    reloop.set(1);
    reloop.set(0);
    ProcessBuffer();
    EXPECT_LT(playPosFrames(), 3 * beat);
}

TEST_F(QuantizeModeTest, WaitMemoryCueCallAtNextBeat) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    pTrack->createAndAddCue(mixxx::CueType::MemoryCue,
            Cue::kNoHotCue,
            mixxx::audio::FramePos(2 * beat),
            mixxx::audio::kInvalidFramePos);
    ProcessBuffer();
    m_pQuantizeEnabled->set(1);
    m_pSnap->set(0);
    setCurrentFramePosition(mixxx::audio::FramePos(8.3 * beat));
    m_pPlay->set(1);
    ControlProxy memoryCue1(m_sGroup1, "memory_cue_1_activate");
    memoryCue1.set(1);
    memoryCue1.set(0);
    const double start = 8.3 * beat;
    double played = playFrames(0.5 * beat);
    EXPECT_NEAR(start + played, playPosFrames(), 2.0);
    played += playFrames(0.4 * beat);
    EXPECT_NEAR(2 * beat + (start + played - 9 * beat), playPosFrames(), 2.0);
}

TEST_F(QuantizeModeTest, WaitMemoryLoopCallAtNextBeat) {
    TrackPointer pTrack = loadTestTrackWithBpm(120.0);
    const auto beat = beatLengthFrames(pTrack);
    pTrack->createAndAddCue(mixxx::CueType::MemoryCue,
            Cue::kNoHotCue,
            mixxx::audio::FramePos(12 * beat),
            mixxx::audio::FramePos(13 * beat));
    ProcessBuffer();
    m_pQuantizeEnabled->set(1);
    m_pSnap->set(0);
    setCurrentFramePosition(mixxx::audio::FramePos(8.3 * beat));
    m_pPlay->set(1);
    ControlProxy memoryCue1(m_sGroup1, "memory_cue_1_activate");
    memoryCue1.set(1);
    memoryCue1.set(0);
    const double start = 8.3 * beat;
    double played = playFrames(0.5 * beat);
    EXPECT_NEAR(start + played, playPosFrames(), 2.0);
    played += playFrames(0.4 * beat);
    EXPECT_NEAR(12 * beat + (start + played - 9 * beat), playPosFrames(), 2.0);
    EXPECT_DOUBLE_EQ(1.0, ControlObject::get(ConfigKey(m_sGroup1, "loop_enabled")));
}

TEST_F(QuantizeModeTest, AllDecksOffKeepsDecksIndependent) {
    ControlProxy quantize2(m_sGroup2, "quantize");
    m_pQuantizeEnabled->set(1);
    quantize2.set(1);
    m_pQuantizeEnabled->set(0);
    EXPECT_DOUBLE_EQ(1.0, quantize2.get());
}

TEST_F(QuantizeModeTest, AllDecksOnSwitchesEveryDeck) {
    ControlProxy quantize2(m_sGroup2, "quantize");
    ControlProxy quantize3(m_sGroup3, "quantize");
    m_pQuantizeEnabled->set(1);
    quantize2.set(1);
    quantize3.set(1);
    m_pAllDecks->set(1);
    m_pQuantizeEnabled->set(0);
    EXPECT_DOUBLE_EQ(0.0, quantize2.get());
    EXPECT_DOUBLE_EQ(0.0, quantize3.get());
    quantize2.set(1);
    EXPECT_DOUBLE_EQ(1.0, m_pQuantizeEnabled->get());
    EXPECT_DOUBLE_EQ(1.0, quantize3.get());
}

TEST_F(QuantizeModeTest, AllDecksOnDoesNotTouchPreviewDeck) {
    ControlProxy quantizePreview(QStringLiteral("[PreviewDeck1]"), QStringLiteral("quantize"));
    quantizePreview.set(1);
    m_pAllDecks->set(1);
    m_pQuantizeEnabled->set(1);
    m_pQuantizeEnabled->set(0);
    EXPECT_DOUBLE_EQ(1.0, quantizePreview.get());
    // A push on the preview deck does not switch the decks.
    ControlProxy quantize2(m_sGroup2, "quantize");
    quantize2.set(1);
    quantizePreview.set(0);
    EXPECT_DOUBLE_EQ(1.0, quantize2.get());
}
// End of AI-generated text.

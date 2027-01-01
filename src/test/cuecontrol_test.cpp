#include "engine/controls/cuecontrol.h"
#include "control/controlpushbutton.h"
#include "mixer/loadsettingscontrols.h"
#include "test/signalpathtest.h"

class CueControlTest : public BaseSignalPathTest {
  protected:
    void SetUp() override {
        BaseSignalPathTest::SetUp();

        m_pQuantizeEnabled = std::make_unique<ControlProxy>(m_sGroup1, "quantize");
        m_pCuePoint = std::make_unique<ControlProxy>(m_sGroup1, "cue_point");
        m_pIntroStartPosition = std::make_unique<ControlProxy>(m_sGroup1, "intro_start_position");
        m_pIntroStartEnabled = std::make_unique<ControlProxy>(m_sGroup1, "intro_start_enabled");
        m_pIntroStartSet = std::make_unique<ControlProxy>(m_sGroup1, "intro_start_set");
        m_pIntroStartClear = std::make_unique<ControlProxy>(m_sGroup1, "intro_start_clear");
        m_pIntroEndPosition = std::make_unique<ControlProxy>(m_sGroup1, "intro_end_position");
        m_pIntroEndEnabled = std::make_unique<ControlProxy>(m_sGroup1, "intro_end_enabled");
        m_pIntroEndSet = std::make_unique<ControlProxy>(m_sGroup1, "intro_end_set");
        m_pIntroEndClear = std::make_unique<ControlProxy>(m_sGroup1, "intro_end_clear");
        m_pOutroStartPosition = std::make_unique<ControlProxy>(m_sGroup1, "outro_start_position");
        m_pOutroStartEnabled = std::make_unique<ControlProxy>(m_sGroup1, "outro_start_enabled");
        m_pOutroStartSet = std::make_unique<ControlProxy>(m_sGroup1, "outro_start_set");
        m_pOutroStartClear = std::make_unique<ControlProxy>(m_sGroup1, "outro_start_clear");
        m_pOutroEndPosition = std::make_unique<ControlProxy>(m_sGroup1, "outro_end_position");
        m_pOutroEndEnabled = std::make_unique<ControlProxy>(m_sGroup1, "outro_end_enabled");
        m_pOutroEndSet = std::make_unique<ControlProxy>(m_sGroup1, "outro_end_set");
        m_pOutroEndClear = std::make_unique<ControlProxy>(m_sGroup1, "outro_end_clear");
    }

    TrackPointer createTestTrack() const {
        const QString kTrackLocationTest = getTestDir().filePath(QStringLiteral("sine-30.wav"));
        const auto pTrack = Track::newTemporary(
                mixxx::FileAccess(mixxx::FileInfo(kTrackLocationTest)));
        pTrack->setAudioProperties(
                mixxx::audio::ChannelCount(2),
                mixxx::audio::SampleRate(44100),
                mixxx::audio::Bitrate(),
                mixxx::Duration::fromSeconds(180));
        return pTrack;
    }

    void loadTrack(TrackPointer pTrack) {
        BaseSignalPathTest::loadTrack(m_pMixerDeck1.get(), pTrack);
        ProcessBuffer();
    }

    TrackPointer createAndLoadFakeTrack() {
        return m_pMixerDeck1->loadFakeTrack(false, 0.0);
    }

    void unloadTrack() {
        m_pMixerDeck1->slotLoadTrack(TrackPointer(),
#ifdef __STEM__
                mixxx::StemChannelSelection(),
#endif
                false);
    }

    mixxx::audio::FramePos getCurrentFramePos() {
        return m_pChannel1->getEngineBuffer()->m_pCueControl->frameInfo().currentPosition;
    }

    void setCurrentFramePos(mixxx::audio::FramePos position) {
        m_pChannel1->getEngineBuffer()->queueNewPlaypos(position, EngineBuffer::SEEK_STANDARD);
        ProcessBuffer();
    }

    std::unique_ptr<ControlProxy> m_pQuantizeEnabled;
    std::unique_ptr<ControlProxy> m_pCuePoint;
    std::unique_ptr<ControlProxy> m_pIntroStartPosition;
    std::unique_ptr<ControlProxy> m_pIntroStartEnabled;
    std::unique_ptr<ControlProxy> m_pIntroStartSet;
    std::unique_ptr<ControlProxy> m_pIntroStartClear;
    std::unique_ptr<ControlProxy> m_pIntroEndPosition;
    std::unique_ptr<ControlProxy> m_pIntroEndEnabled;
    std::unique_ptr<ControlProxy> m_pIntroEndSet;
    std::unique_ptr<ControlProxy> m_pIntroEndClear;
    std::unique_ptr<ControlProxy> m_pOutroStartPosition;
    std::unique_ptr<ControlProxy> m_pOutroStartEnabled;
    std::unique_ptr<ControlProxy> m_pOutroStartSet;
    std::unique_ptr<ControlProxy> m_pOutroStartClear;
    std::unique_ptr<ControlProxy> m_pOutroEndPosition;
    std::unique_ptr<ControlProxy> m_pOutroEndEnabled;
    std::unique_ptr<ControlProxy> m_pOutroEndSet;
    std::unique_ptr<ControlProxy> m_pOutroEndClear;
};

TEST_F(CueControlTest, LoadUnloadTrack) {
    constexpr auto kCuePosition = mixxx::audio::FramePos(100);
    constexpr auto kIntroStartPosition = mixxx::audio::FramePos(150);
    constexpr auto kIntroEndPosition = mixxx::audio::FramePos(200);
    constexpr auto kOutroStartPosition = mixxx::audio::FramePos(250);
    constexpr auto kOutroEndPosition = mixxx::audio::FramePos(300);

    TrackPointer pTrack = createTestTrack();
    pTrack->setMainCuePosition(kCuePosition);
    auto pIntro = pTrack->createAndAddCue(
            mixxx::CueType::Intro,
            Cue::kNoHotCue,
            kIntroStartPosition,
            kIntroEndPosition);
    auto pOutro = pTrack->createAndAddCue(
            mixxx::CueType::Outro,
            Cue::kNoHotCue,
            kOutroStartPosition,
            kOutroEndPosition);

    loadTrack(pTrack);

    EXPECT_FRAMEPOS_EQ_CONTROL(kCuePosition, m_pCuePoint);
    EXPECT_FRAMEPOS_EQ_CONTROL(kIntroStartPosition, m_pIntroStartPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(kIntroEndPosition, m_pIntroEndPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(kOutroStartPosition, m_pOutroStartPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(kOutroEndPosition, m_pOutroEndPosition);
    EXPECT_TRUE(m_pIntroStartEnabled->toBool());
    EXPECT_TRUE(m_pIntroEndEnabled->toBool());
    EXPECT_TRUE(m_pOutroStartEnabled->toBool());
    EXPECT_TRUE(m_pOutroEndEnabled->toBool());

    unloadTrack();

    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pCuePoint);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pIntroStartPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pIntroEndPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pOutroStartPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pOutroEndPosition);
    EXPECT_FALSE(m_pIntroStartEnabled->toBool());
    EXPECT_FALSE(m_pIntroEndEnabled->toBool());
    EXPECT_FALSE(m_pOutroStartEnabled->toBool());
    EXPECT_FALSE(m_pOutroEndEnabled->toBool());
}

TEST_F(CueControlTest, LoadTrackWithDetectedCues) {
    constexpr auto kCuePosition = mixxx::audio::FramePos(100);
    constexpr auto kOutroEndPosition = mixxx::audio::FramePos(200);

    TrackPointer pTrack = createTestTrack();
    pTrack->setMainCuePosition(kCuePosition);
    auto pIntro = pTrack->createAndAddCue(
            mixxx::CueType::Intro,
            Cue::kNoHotCue,
            kCuePosition,
            mixxx::audio::kInvalidFramePos);
    auto pOutro = pTrack->createAndAddCue(
            mixxx::CueType::Outro,
            Cue::kNoHotCue,
            mixxx::audio::kInvalidFramePos,
            kOutroEndPosition);

    loadTrack(pTrack);

    EXPECT_FRAMEPOS_EQ_CONTROL(kCuePosition, m_pCuePoint);
    EXPECT_FRAMEPOS_EQ_CONTROL(kCuePosition, m_pIntroStartPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pIntroEndPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pOutroStartPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(kOutroEndPosition, m_pOutroEndPosition);
    EXPECT_TRUE(m_pIntroStartEnabled->toBool());
    EXPECT_FALSE(m_pIntroEndEnabled->toBool());
    EXPECT_FALSE(m_pOutroStartEnabled->toBool());
    EXPECT_TRUE(m_pOutroEndEnabled->toBool());
}

TEST_F(CueControlTest, LoadTrackWithIntroEndAndOutroStart) {
    constexpr auto kIntroEndPosition = mixxx::audio::FramePos(150);
    constexpr auto kOutroStartPosition = mixxx::audio::FramePos(250);

    TrackPointer pTrack = createTestTrack();
    auto pIntro = pTrack->createAndAddCue(
            mixxx::CueType::Intro,
            Cue::kNoHotCue,
            mixxx::audio::kInvalidFramePos,
            kIntroEndPosition);
    auto pOutro = pTrack->createAndAddCue(
            mixxx::CueType::Outro,
            Cue::kNoHotCue,
            kOutroStartPosition,
            mixxx::audio::kInvalidFramePos);

    loadTrack(pTrack);

    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kStartFramePos, m_pCuePoint);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pIntroStartPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(kIntroEndPosition, m_pIntroEndPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(kOutroStartPosition, m_pOutroStartPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pOutroEndPosition);
    EXPECT_FALSE(m_pIntroStartEnabled->toBool());
    EXPECT_TRUE(m_pIntroEndEnabled->toBool());
    EXPECT_TRUE(m_pOutroStartEnabled->toBool());
    EXPECT_FALSE(m_pOutroEndEnabled->toBool());
}

TEST_F(CueControlTest, LoadAutodetectedCues_QuantizeEnabled) {
    m_pQuantizeEnabled->set(1);

    TrackPointer pTrack = createTestTrack();
    pTrack->trySetBpm(120.0);

    const mixxx::audio::SampleRate sampleRate = pTrack->getSampleRate();
    const double bpm = pTrack->getBpm();
    const double beatLengthFrames = (60.0 * sampleRate / bpm);

    const auto kIntroStartPosition = mixxx::audio::FramePos(2.1 * beatLengthFrames);
    const auto kQuantizedIntroStartPosition = mixxx::audio::FramePos(2.0 * beatLengthFrames);
    const auto kIntroEndPosition = mixxx::audio::FramePos(3.7 * beatLengthFrames);
    const auto kQuantizedIntroEndPosition = mixxx::audio::FramePos(4.0 * beatLengthFrames);
    const auto kOutroStartPosition = mixxx::audio::FramePos(11.1 * beatLengthFrames);
    const auto kQuantizedOutroStartPosition = mixxx::audio::FramePos(11.0 * beatLengthFrames);
    const auto kOutroEndPosition = mixxx::audio::FramePos(15.5 * beatLengthFrames);
    const auto kQuantizedOutroEndPosition = mixxx::audio::FramePos(16.0 * beatLengthFrames);

    pTrack->setMainCuePosition(mixxx::audio::FramePos(1.9 * beatLengthFrames));

    auto pIntro = pTrack->createAndAddCue(
            mixxx::CueType::Intro,
            Cue::kNoHotCue,
            kIntroStartPosition,
            kIntroEndPosition);

    auto pOutro = pTrack->createAndAddCue(
            mixxx::CueType::Outro,
            Cue::kNoHotCue,
            kOutroStartPosition,
            kOutroEndPosition);

    loadTrack(pTrack);

    EXPECT_FRAMEPOS_EQ_CONTROL(kQuantizedIntroStartPosition, m_pCuePoint);
    EXPECT_FRAMEPOS_EQ_CONTROL(kQuantizedIntroStartPosition, m_pIntroStartPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(kQuantizedIntroEndPosition, m_pIntroEndPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(kQuantizedOutroStartPosition, m_pOutroStartPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(kQuantizedOutroEndPosition, m_pOutroEndPosition);
}

TEST_F(CueControlTest, LoadAutodetectedCues_QuantizeEnabledNoBeats) {
    m_pQuantizeEnabled->set(1);

    TrackPointer pTrack = createTestTrack();
    pTrack->trySetBpm(0.0);

    constexpr auto kCuePosition = mixxx::audio::FramePos(100);
    pTrack->setMainCuePosition(kCuePosition);

    auto pIntro = pTrack->createAndAddCue(
            mixxx::CueType::Intro,
            Cue::kNoHotCue,
            mixxx::audio::FramePos(250.0),
            mixxx::audio::FramePos(400.0));

    auto pOutro = pTrack->createAndAddCue(
            mixxx::CueType::Outro,
            Cue::kNoHotCue,
            mixxx::audio::FramePos(550.0),
            mixxx::audio::FramePos(800.0));

    loadTrack(pTrack);

    EXPECT_FRAMEPOS_EQ_CONTROL(kCuePosition, m_pCuePoint);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(250.0), m_pIntroStartPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(400.0), m_pIntroEndPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(550.0), m_pOutroStartPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(800.0), m_pOutroEndPosition);
}

TEST_F(CueControlTest, LoadAutodetectedCues_QuantizeDisabled) {
    m_pQuantizeEnabled->set(0);

    TrackPointer pTrack = createTestTrack();
    pTrack->trySetBpm(120.0);

    pTrack->setMainCuePosition(mixxx::audio::FramePos(240.0));

    auto pIntro = pTrack->createAndAddCue(
            mixxx::CueType::Intro,
            Cue::kNoHotCue,
            mixxx::audio::FramePos(210.0),
            mixxx::audio::FramePos(330.0));

    auto pOutro = pTrack->createAndAddCue(
            mixxx::CueType::Outro,
            Cue::kNoHotCue,
            mixxx::audio::FramePos(770.0),
            mixxx::audio::FramePos(990.0));

    loadTrack(pTrack);

    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(240.0), m_pCuePoint);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(210.0), m_pIntroStartPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(330.0), m_pIntroEndPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(770.0), m_pOutroStartPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(990.0), m_pOutroEndPosition);
}

TEST_F(CueControlTest, SeekOnLoadDefault) {
    // Default is to load at the intro start
    TrackPointer pTrack = createTestTrack();
    auto pIntro = pTrack->createAndAddCue(
            mixxx::CueType::Intro,
            Cue::kNoHotCue,
            mixxx::audio::FramePos(250.0),
            mixxx::audio::FramePos(400.0));

    loadTrack(pTrack);

    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(250.0), m_pIntroStartPosition);
    EXPECT_FRAMEPOS_EQ(mixxx::audio::FramePos(250.0), getCurrentFramePos());
}

TEST_F(CueControlTest, SeekOnLoadMainCue) {
    config()->set(ConfigKey("[Controls]", "CueRecall"),
            ConfigValue(static_cast<int>(SeekOnLoadMode::MainCue)));
    TrackPointer pTrack = createTestTrack();
    loadTrack(pTrack);

    // We expect a cue point at the very beginning
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kStartFramePos, m_pCuePoint);
    EXPECT_FRAMEPOS_EQ(mixxx::audio::kStartFramePos, getCurrentFramePos());

    // Move cue like silence analysis does and check if track is following it
    pTrack->setMainCuePosition(mixxx::audio::FramePos(200.0));
    pTrack->analysisFinished();
    ProcessBuffer();

    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(200.0), m_pCuePoint);
    EXPECT_FRAMEPOS_EQ(mixxx::audio::FramePos(200.0), getCurrentFramePos());
}

TEST_F(CueControlTest, DontSeekOnLoadMainCue) {
    config()->set(ConfigKey("[Controls]", "CueRecall"),
            ConfigValue(static_cast<int>(SeekOnLoadMode::MainCue)));
    TrackPointer pTrack = createTestTrack();
    pTrack->setMainCuePosition(mixxx::audio::FramePos(100.0));

    // The Track should not follow cue changes due to the analyzer if the
    // track has been manual seeked before.
    loadTrack(pTrack);

    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(100.0), m_pCuePoint);
    EXPECT_FRAMEPOS_EQ(mixxx::audio::FramePos(100.0), getCurrentFramePos());

    // Manually seek  the track
    setCurrentFramePos(mixxx::audio::FramePos(200.0));

    // Move cue like silence analysis does and check if track is following it
    pTrack->setMainCuePosition(mixxx::audio::FramePos(400.0));
    pTrack->analysisFinished();
    ProcessBuffer();

    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(400.0), m_pCuePoint);
    EXPECT_FRAMEPOS_EQ(mixxx::audio::FramePos(200.0), getCurrentFramePos());
}

TEST_F(CueControlTest, SeekOnLoadDefault_CueInPreroll) {
    config()->set(ConfigKey("[Controls]", "CueRecall"),
            ConfigValue(static_cast<int>(SeekOnLoadMode::MainCue)));
    TrackPointer pTrack = createTestTrack();
    pTrack->setMainCuePosition(mixxx::audio::FramePos(-100.0));

    loadTrack(pTrack);

    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(-100.0), m_pCuePoint);
    EXPECT_FRAMEPOS_EQ(mixxx::audio::FramePos(-100.0), getCurrentFramePos());

    // Move cue like silence analysis does and check if track is following it
    pTrack->setMainCuePosition(mixxx::audio::FramePos(-200.0));
    pTrack->analysisFinished();
    ProcessBuffer();

    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(-200.0), m_pCuePoint);
    EXPECT_FRAMEPOS_EQ(mixxx::audio::FramePos(-200.0), getCurrentFramePos());
}

TEST_F(CueControlTest, FollowCueOnQuantize) {
    m_pQuantizeEnabled->set(0);
    config()->set(ConfigKey("[Controls]", "CueRecall"),
            ConfigValue(static_cast<int>(SeekOnLoadMode::MainCue)));
    TrackPointer pTrack = createTestTrack();
    pTrack->trySetBpm(120.0);

    const mixxx::audio::SampleRate sampleRate = pTrack->getSampleRate();
    const double bpm = pTrack->getBpm();
    const mixxx::audio::FrameDiff_t beatLengthFrames = (60.0 * sampleRate / bpm);
    const auto cuePos = mixxx::audio::FramePos(1.8 * beatLengthFrames);
    const auto quantizedCuePos = mixxx::audio::FramePos(2.0 * beatLengthFrames);
    pTrack->setMainCuePosition(cuePos);

    loadTrack(pTrack);

    EXPECT_FRAMEPOS_EQ_CONTROL(cuePos, m_pCuePoint);
    EXPECT_FRAMEPOS_EQ(cuePos, getCurrentFramePos());

    // enable quantization and expect current position to follow
    m_pQuantizeEnabled->set(1);
    ProcessBuffer();
    EXPECT_FRAMEPOS_EQ_CONTROL(quantizedCuePos, m_pCuePoint);
    EXPECT_FRAMEPOS_EQ(quantizedCuePos, getCurrentFramePos());

    // move current position to track start
    m_pQuantizeEnabled->set(0);
    ProcessBuffer();
    setCurrentFramePos(mixxx::audio::kStartFramePos);
    ProcessBuffer();
    EXPECT_FRAMEPOS_EQ(mixxx::audio::kStartFramePos, getCurrentFramePos());

    // enable quantization again and expect play position to stay at track start
    m_pQuantizeEnabled->set(1);
    ProcessBuffer();
    EXPECT_FRAMEPOS_EQ_CONTROL(quantizedCuePos, m_pCuePoint);
    EXPECT_FRAMEPOS_EQ(mixxx::audio::kStartFramePos, getCurrentFramePos());
}

TEST_F(CueControlTest, SeekOnSetCueCDJ) {
    // Regression test for https://github.com/mixxxdj/mixxx/issues/10551
    config()->set(ConfigKey("[Controls]", "CueRecall"),
            ConfigValue(static_cast<int>(SeekOnLoadMode::MainCue)));
    m_pQuantizeEnabled->set(1);
    TrackPointer pTrack = createTestTrack();
    pTrack->trySetBpm(120.0);

    const mixxx::audio::SampleRate sampleRate = pTrack->getSampleRate();
    const double bpm = pTrack->getBpm();
    const mixxx::audio::FrameDiff_t beatLengthFrames = (60.0 * sampleRate / bpm);
    const auto cuePos = mixxx::audio::FramePos(10 * beatLengthFrames);
    pTrack->setMainCuePosition(cuePos);

    loadTrack(pTrack);

    EXPECT_FRAMEPOS_EQ_CONTROL(cuePos, m_pCuePoint);
    EXPECT_FRAMEPOS_EQ(cuePos, getCurrentFramePos());

    // Change the playpos and move the cue point there.
    const auto newCuePos = mixxx::audio::FramePos(2.0 * beatLengthFrames);
    setCurrentFramePos(newCuePos);
    m_pChannel1->getEngineBuffer()->m_pCueControl->cueCDJ(1.0);
    ProcessBuffer();

    // Cue point and playpos should be at the same position.
    EXPECT_FRAMEPOS_EQ_CONTROL(newCuePos, m_pCuePoint);
    EXPECT_FRAMEPOS_EQ(newCuePos, getCurrentFramePos());
}

TEST_F(CueControlTest, SeekOnSetCuePlay) {
    // Regression test for https://github.com/mixxxdj/mixxx/issues/10551
    config()->set(ConfigKey("[Controls]", "CueRecall"),
            ConfigValue(static_cast<int>(SeekOnLoadMode::MainCue)));
    m_pQuantizeEnabled->set(1);
    TrackPointer pTrack = createTestTrack();
    pTrack->trySetBpm(120.0);

    const mixxx::audio::SampleRate sampleRate = pTrack->getSampleRate();
    const double bpm = pTrack->getBpm();
    const mixxx::audio::FrameDiff_t beatLengthFrames = (60.0 * sampleRate / bpm);
    const auto cuePos = mixxx::audio::FramePos(10 * beatLengthFrames);
    pTrack->setMainCuePosition(cuePos);

    loadTrack(pTrack);

    EXPECT_FRAMEPOS_EQ_CONTROL(cuePos, m_pCuePoint);
    EXPECT_FRAMEPOS_EQ(cuePos, getCurrentFramePos());

    // Change the playpos and do a cuePlay.
    const auto newCuePos = mixxx::audio::FramePos(2.0 * beatLengthFrames);
    setCurrentFramePos(newCuePos);
    m_pChannel1->getEngineBuffer()->m_pCueControl->cuePlay(1.0);
    ProcessBuffer();

    // Cue point and playpos should be at the same position.
    EXPECT_FRAMEPOS_EQ_CONTROL(newCuePos, m_pCuePoint);
    EXPECT_FRAMEPOS_EQ(newCuePos, getCurrentFramePos());
}

TEST_F(CueControlTest, IntroCue_SetStartEnd_ClearStartEnd) {
    TrackPointer pTrack = createAndLoadFakeTrack();

    // Set intro start cue
    setCurrentFramePos(mixxx::audio::FramePos(100.0));
    m_pIntroStartSet->set(1);
    m_pIntroStartSet->set(0);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(100.0), m_pIntroStartPosition);
    EXPECT_TRUE(m_pIntroStartEnabled->toBool());
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pIntroEndPosition);
    EXPECT_FALSE(m_pIntroEndEnabled->toBool());

    CuePointer pCue = pTrack->findCueByType(mixxx::CueType::Intro);
    EXPECT_NE(nullptr, pCue);
    if (pCue != nullptr) {
        EXPECT_FRAMEPOS_EQ(mixxx::audio::FramePos(100.0), pCue->getPosition());
        EXPECT_DOUBLE_EQ(0.0, pCue->getLengthFrames());
    }

    // Set intro end cue
    setCurrentFramePos(mixxx::audio::FramePos(500.0));
    m_pIntroEndSet->set(1);
    m_pIntroEndSet->set(0);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(100.0), m_pIntroStartPosition);
    EXPECT_TRUE(m_pIntroStartEnabled->toBool());
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(500.0), m_pIntroEndPosition);
    EXPECT_TRUE(m_pIntroEndEnabled->toBool());

    pCue = pTrack->findCueByType(mixxx::CueType::Intro);
    EXPECT_NE(nullptr, pCue);
    if (pCue != nullptr) {
        EXPECT_FRAMEPOS_EQ(mixxx::audio::FramePos(100.0), pCue->getPosition());
        EXPECT_DOUBLE_EQ(400.0, pCue->getLengthFrames());
    }

    // Clear intro start cue
    m_pIntroStartClear->set(1);
    m_pIntroStartClear->set(0);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pIntroStartPosition);
    EXPECT_FALSE(m_pIntroStartEnabled->toBool());
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(500.0), m_pIntroEndPosition);
    EXPECT_TRUE(m_pIntroEndEnabled->toBool());

    pCue = pTrack->findCueByType(mixxx::CueType::Intro);
    EXPECT_NE(nullptr, pCue);
    if (pCue != nullptr) {
        EXPECT_FRAMEPOS_EQ(mixxx::audio::kInvalidFramePos, pCue->getPosition());
        EXPECT_DOUBLE_EQ(500.0, pCue->getLengthFrames());
    }

    // Clear intro end cue
    m_pIntroEndClear->set(1);
    m_pIntroEndClear->set(0);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pIntroStartPosition);
    EXPECT_FALSE(m_pIntroStartEnabled->toBool());
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pIntroEndPosition);
    EXPECT_FALSE(m_pIntroEndEnabled->toBool());

    EXPECT_EQ(nullptr, pTrack->findCueByType(mixxx::CueType::Intro));
}

TEST_F(CueControlTest, OutroCue_SetStartEnd_ClearStartEnd) {
    TrackPointer pTrack = createAndLoadFakeTrack();

    // Set outro start cue
    setCurrentFramePos(mixxx::audio::FramePos(750.0));
    m_pOutroStartSet->set(1);
    m_pOutroStartSet->set(0);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(750.0), m_pOutroStartPosition);
    EXPECT_TRUE(m_pOutroStartEnabled->toBool());
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pOutroEndPosition);
    EXPECT_FALSE(m_pOutroEndEnabled->toBool());

    CuePointer pCue = pTrack->findCueByType(mixxx::CueType::Outro);
    EXPECT_NE(nullptr, pCue);
    if (pCue != nullptr) {
        EXPECT_FRAMEPOS_EQ(mixxx::audio::FramePos(750.0), pCue->getPosition());
        EXPECT_DOUBLE_EQ(0.0, pCue->getLengthFrames());
    }

    // Set outro end cue
    setCurrentFramePos(mixxx::audio::FramePos(1000.0));
    m_pOutroEndSet->set(1);
    m_pOutroEndSet->set(0);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(750.0), m_pOutroStartPosition);
    EXPECT_TRUE(m_pOutroStartEnabled->toBool());
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(1000.0), m_pOutroEndPosition);
    EXPECT_TRUE(m_pOutroEndEnabled->toBool());

    pCue = pTrack->findCueByType(mixxx::CueType::Outro);
    EXPECT_NE(nullptr, pCue);
    if (pCue != nullptr) {
        EXPECT_FRAMEPOS_EQ(mixxx::audio::FramePos(750.0), pCue->getPosition());
        EXPECT_DOUBLE_EQ(250.0, pCue->getLengthFrames());
    }

    // Clear outro start cue
    m_pOutroStartClear->set(1);
    m_pOutroStartClear->set(0);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pOutroStartPosition);
    EXPECT_FALSE(m_pOutroStartEnabled->toBool());
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::FramePos(1000.0), m_pOutroEndPosition);
    EXPECT_TRUE(m_pOutroEndEnabled->toBool());

    pCue = pTrack->findCueByType(mixxx::CueType::Outro);
    EXPECT_NE(nullptr, pCue);
    if (pCue != nullptr) {
        EXPECT_FRAMEPOS_EQ(mixxx::audio::kInvalidFramePos, pCue->getPosition());
        EXPECT_DOUBLE_EQ(1000.0, pCue->getLengthFrames());
    }

    // Clear outro end cue
    m_pOutroEndClear->set(1);
    m_pOutroEndClear->set(0);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pOutroStartPosition);
    EXPECT_FALSE(m_pOutroStartEnabled->toBool());
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pOutroEndPosition);
    EXPECT_FALSE(m_pOutroEndEnabled->toBool());

    EXPECT_EQ(nullptr, pTrack->findCueByType(mixxx::CueType::Outro));
}

class MemoryCueControlTest : public CueControlTest {
  protected:
    void SetUp() override {
        CueControlTest::SetUp();
        m_pMemoryCueSet = std::make_unique<ControlProxy>(m_sGroup1, "memory_cue_set");
        m_pMemoryCueNext = std::make_unique<ControlProxy>(m_sGroup1, "memory_cue_next");
        m_pMemoryCuePrev = std::make_unique<ControlProxy>(m_sGroup1, "memory_cue_prev");
        m_pMemoryCueDelete = std::make_unique<ControlProxy>(m_sGroup1, "memory_cue_delete");
        m_pMemoryCueCount = std::make_unique<ControlProxy>(m_sGroup1, "memory_cue_count");
        m_pMemoryCue1Position = std::make_unique<ControlProxy>(
                m_sGroup1, "memory_cue_1_position");
        m_pMemoryCue1EndPosition = std::make_unique<ControlProxy>(
                m_sGroup1, "memory_cue_1_end_position");
        m_pMemoryCue2Position = std::make_unique<ControlProxy>(
                m_sGroup1, "memory_cue_2_position");
        m_pLoopStartPosition = std::make_unique<ControlProxy>(m_sGroup1, "loop_start_position");
        m_pLoopEndPosition = std::make_unique<ControlProxy>(m_sGroup1, "loop_end_position");
        m_pLoopEnabled = std::make_unique<ControlProxy>(m_sGroup1, "loop_enabled");
        m_pReloopToggle = std::make_unique<ControlProxy>(m_sGroup1, "reloop_toggle");
        m_pQuantizeEnabled->set(0);
    }

    static QList<CuePointer> memoryCues(const TrackPointer& pTrack) {
        QList<CuePointer> cues;
        const QList<CuePointer> cuePoints = pTrack->getCuePoints();
        for (const CuePointer& pCue : cuePoints) {
            if (pCue->getType() == mixxx::CueType::MemoryCue) {
                cues.append(pCue);
            }
        }
        return cues;
    }

    void trigger(const std::unique_ptr<ControlProxy>& pControl) {
        pControl->set(1);
        pControl->set(0);
        ProcessBuffer();
    }

    std::unique_ptr<ControlProxy> m_pMemoryCueSet;
    std::unique_ptr<ControlProxy> m_pMemoryCueNext;
    std::unique_ptr<ControlProxy> m_pMemoryCuePrev;
    std::unique_ptr<ControlProxy> m_pMemoryCueDelete;
    std::unique_ptr<ControlProxy> m_pMemoryCueCount;
    std::unique_ptr<ControlProxy> m_pMemoryCue1Position;
    std::unique_ptr<ControlProxy> m_pMemoryCue1EndPosition;
    std::unique_ptr<ControlProxy> m_pMemoryCue2Position;
    std::unique_ptr<ControlProxy> m_pLoopStartPosition;
    std::unique_ptr<ControlProxy> m_pLoopEndPosition;
    std::unique_ptr<ControlProxy> m_pLoopEnabled;
    std::unique_ptr<ControlProxy> m_pReloopToggle;
};

TEST_F(MemoryCueControlTest, SetStoresMemoryCueOnce) {
    constexpr auto kPosition = mixxx::audio::FramePos(1000);
    TrackPointer pTrack = createTestTrack();
    loadTrack(pTrack);

    setCurrentFramePos(kPosition);
    trigger(m_pMemoryCueSet);

    QList<CuePointer> cues = memoryCues(pTrack);
    ASSERT_EQ(1, cues.size());
    EXPECT_FRAMEPOS_EQ(kPosition, cues.first()->getPosition());
    EXPECT_FALSE(cues.first()->getEndPosition().isValid());
    EXPECT_EQ(Cue::kNoHotCue, cues.first()->getHotCue());
    EXPECT_EQ(1.0, m_pMemoryCueCount->get());
    EXPECT_FRAMEPOS_EQ_CONTROL(kPosition, m_pMemoryCue1Position);
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pMemoryCue1EndPosition);

    // Storing the same position again keeps a single memory cue.
    trigger(m_pMemoryCueSet);
    EXPECT_EQ(1, memoryCues(pTrack).size());
}

TEST_F(MemoryCueControlTest, SetStoresActiveLoopAsMemoryLoop) {
    constexpr auto kLoopStart = mixxx::audio::FramePos(1000);
    constexpr auto kLoopEnd = mixxx::audio::FramePos(5000);
    TrackPointer pTrack = createTestTrack();
    loadTrack(pTrack);

    setCurrentFramePos(kLoopStart);
    m_pLoopStartPosition->set(kLoopStart.toEngineSamplePos());
    m_pLoopEndPosition->set(kLoopEnd.toEngineSamplePos());
    trigger(m_pReloopToggle);
    ASSERT_TRUE(m_pLoopEnabled->toBool());

    trigger(m_pMemoryCueSet);

    const QList<CuePointer> cues = memoryCues(pTrack);
    ASSERT_EQ(1, cues.size());
    EXPECT_FRAMEPOS_EQ(kLoopStart, cues.first()->getPosition());
    EXPECT_FRAMEPOS_EQ(kLoopEnd, cues.first()->getEndPosition());
    EXPECT_FRAMEPOS_EQ_CONTROL(kLoopEnd, m_pMemoryCue1EndPosition);
}

TEST_F(MemoryCueControlTest, ControlsAreSortedByPosition) {
    constexpr auto kFirst = mixxx::audio::FramePos(1000);
    constexpr auto kSecond = mixxx::audio::FramePos(3000);
    TrackPointer pTrack = createTestTrack();
    pTrack->createAndAddCue(mixxx::CueType::MemoryCue,
            Cue::kNoHotCue,
            kSecond,
            mixxx::audio::kInvalidFramePos);
    pTrack->createAndAddCue(mixxx::CueType::MemoryCue,
            Cue::kNoHotCue,
            kFirst,
            mixxx::audio::kInvalidFramePos);
    loadTrack(pTrack);

    EXPECT_EQ(2.0, m_pMemoryCueCount->get());
    EXPECT_FRAMEPOS_EQ_CONTROL(kFirst, m_pMemoryCue1Position);
    EXPECT_FRAMEPOS_EQ_CONTROL(kSecond, m_pMemoryCue2Position);

    unloadTrack();
    EXPECT_EQ(0.0, m_pMemoryCueCount->get());
    EXPECT_FRAMEPOS_EQ_CONTROL(mixxx::audio::kInvalidFramePos, m_pMemoryCue1Position);
}

TEST_F(MemoryCueControlTest, CallNextAndPrev) {
    constexpr auto kFirst = mixxx::audio::FramePos(1000);
    constexpr auto kSecond = mixxx::audio::FramePos(3000);
    TrackPointer pTrack = createTestTrack();
    pTrack->createAndAddCue(mixxx::CueType::MemoryCue,
            Cue::kNoHotCue,
            kFirst,
            mixxx::audio::kInvalidFramePos);
    pTrack->createAndAddCue(mixxx::CueType::MemoryCue,
            Cue::kNoHotCue,
            kSecond,
            mixxx::audio::kInvalidFramePos);
    loadTrack(pTrack);
    setCurrentFramePos(mixxx::audio::kStartFramePos);

    // Calling a memory cue seeks to it and makes it the cue point.
    trigger(m_pMemoryCueNext);
    EXPECT_FRAMEPOS_EQ(kFirst, getCurrentFramePos());
    EXPECT_FRAMEPOS_EQ_CONTROL(kFirst, m_pCuePoint);

    trigger(m_pMemoryCueNext);
    EXPECT_FRAMEPOS_EQ(kSecond, getCurrentFramePos());
    EXPECT_FRAMEPOS_EQ_CONTROL(kSecond, m_pCuePoint);

    // There is no memory cue after the last one.
    trigger(m_pMemoryCueNext);
    EXPECT_FRAMEPOS_EQ(kSecond, getCurrentFramePos());

    // Just after the called memory cue, calling the previous one goes to the
    // one before it.
    setCurrentFramePos(kSecond + 100);
    trigger(m_pMemoryCuePrev);
    EXPECT_FRAMEPOS_EQ(kFirst, getCurrentFramePos());
    EXPECT_FRAMEPOS_EQ_CONTROL(kFirst, m_pCuePoint);
}

TEST_F(MemoryCueControlTest, CallMemoryLoopEnablesLoop) {
    constexpr auto kLoopStart = mixxx::audio::FramePos(1000);
    constexpr auto kLoopEnd = mixxx::audio::FramePos(5000);
    TrackPointer pTrack = createTestTrack();
    pTrack->createAndAddCue(mixxx::CueType::MemoryCue, Cue::kNoHotCue, kLoopStart, kLoopEnd);
    loadTrack(pTrack);
    setCurrentFramePos(mixxx::audio::kStartFramePos);

    trigger(m_pMemoryCueNext);

    EXPECT_FRAMEPOS_EQ(kLoopStart, getCurrentFramePos());
    EXPECT_TRUE(m_pLoopEnabled->toBool());
    EXPECT_FRAMEPOS_EQ_CONTROL(kLoopStart, m_pLoopStartPosition);
    EXPECT_FRAMEPOS_EQ_CONTROL(kLoopEnd, m_pLoopEndPosition);
}

TEST_F(MemoryCueControlTest, DeleteRemovesCalledMemoryCue) {
    // Further apart than the delete tolerance (50 ms) from the track start.
    constexpr auto kFirst = mixxx::audio::FramePos(44100);
    constexpr auto kSecond = mixxx::audio::FramePos(88200);
    TrackPointer pTrack = createTestTrack();
    pTrack->createAndAddCue(mixxx::CueType::MemoryCue,
            Cue::kNoHotCue,
            kFirst,
            mixxx::audio::kInvalidFramePos);
    pTrack->createAndAddCue(mixxx::CueType::MemoryCue,
            Cue::kNoHotCue,
            kSecond,
            mixxx::audio::kInvalidFramePos);
    loadTrack(pTrack);
    setCurrentFramePos(mixxx::audio::kStartFramePos);

    // Nothing to delete away from any memory cue.
    trigger(m_pMemoryCueDelete);
    EXPECT_EQ(2, memoryCues(pTrack).size());

    trigger(m_pMemoryCueNext);
    trigger(m_pMemoryCueDelete);

    const QList<CuePointer> cues = memoryCues(pTrack);
    ASSERT_EQ(1, cues.size());
    EXPECT_FRAMEPOS_EQ(kSecond, cues.first()->getPosition());
    EXPECT_EQ(1.0, m_pMemoryCueCount->get());
    EXPECT_FRAMEPOS_EQ_CONTROL(kSecond, m_pMemoryCue1Position);
}

// AI-generated (Claude Code). Start of AI-generated text.
// memory_cue_N_activate calls the N-th memory cue in time order, from any
// play position (also backwards), and makes it the cue point.
// End of AI-generated text.
TEST_F(CueControlTest, MemoryCueActivateJumps) {
    m_pQuantizeEnabled->set(0);
    constexpr auto kFirst = mixxx::audio::FramePos(44100);
    constexpr auto kSecond = mixxx::audio::FramePos(88200);
    constexpr auto kThird = mixxx::audio::FramePos(132300);
    TrackPointer pTrack = createTestTrack();
    // Added out of time order: the index follows the position.
    for (const auto position : {kThird, kFirst, kSecond}) {
        pTrack->createAndAddCue(mixxx::CueType::MemoryCue,
                Cue::kNoHotCue,
                position,
                mixxx::audio::kInvalidFramePos);
    }
    loadTrack(pTrack);
    setCurrentFramePos(mixxx::audio::kStartFramePos);

    auto pActivate2 = std::make_unique<ControlProxy>(m_sGroup1, "memory_cue_2_activate");
    auto pActivate1 = std::make_unique<ControlProxy>(m_sGroup1, "memory_cue_1_activate");
    ASSERT_TRUE(pActivate2->valid());

    pActivate2->set(1);
    pActivate2->set(0);
    ProcessBuffer();
    EXPECT_FRAMEPOS_EQ(kSecond, getCurrentFramePos());
    EXPECT_FRAMEPOS_EQ_CONTROL(kSecond, m_pCuePoint);

    // Back to the first one, which memory_cue_next cannot do.
    pActivate1->set(1);
    pActivate1->set(0);
    ProcessBuffer();
    EXPECT_FRAMEPOS_EQ(kFirst, getCurrentFramePos());
    EXPECT_FRAMEPOS_EQ_CONTROL(kFirst, m_pCuePoint);

    // The activated memory cue is the one memory_cue_delete removes.
    auto pDelete = std::make_unique<ControlProxy>(m_sGroup1, "memory_cue_delete");
    pDelete->set(1);
    pDelete->set(0);
    ProcessBuffer();
    auto pCount = std::make_unique<ControlProxy>(m_sGroup1, "memory_cue_count");
    EXPECT_EQ(2.0, pCount->get());
    auto pPosition1 = std::make_unique<ControlProxy>(m_sGroup1, "memory_cue_1_position");
    EXPECT_FRAMEPOS_EQ_CONTROL(kSecond, pPosition1);
}

// AI-generated (Claude Code). Start of AI-generated text.
// memory_cue_N_activate does nothing when there is no N-th memory cue.
// End of AI-generated text.
TEST_F(CueControlTest, MemoryCueActivateOutOfRangeIgnored) {
    m_pQuantizeEnabled->set(0);
    constexpr auto kOnly = mixxx::audio::FramePos(44100);
    constexpr auto kStart = mixxx::audio::FramePos(1000);
    TrackPointer pTrack = createTestTrack();
    pTrack->createAndAddCue(mixxx::CueType::MemoryCue,
            Cue::kNoHotCue,
            kOnly,
            mixxx::audio::kInvalidFramePos);
    loadTrack(pTrack);
    setCurrentFramePos(kStart);
    const double cuePointBefore = m_pCuePoint->get();

    for (const int index : {2, kMaxNumberOfMemoryCueMarks}) {
        auto pActivate = std::make_unique<ControlProxy>(
                m_sGroup1, QStringLiteral("memory_cue_%1_activate").arg(index));
        ASSERT_TRUE(pActivate->valid());
        pActivate->set(1);
        pActivate->set(0);
        ProcessBuffer();
        EXPECT_FRAMEPOS_EQ(kStart, getCurrentFramePos());
        EXPECT_EQ(cuePointBefore, m_pCuePoint->get());
    }

    // No track: nothing happens and nothing crashes.
    unloadTrack();
    auto pActivate1 = std::make_unique<ControlProxy>(m_sGroup1, "memory_cue_1_activate");
    pActivate1->set(1);
    pActivate1->set(0);
    EXPECT_EQ(Cue::kNoPosition, m_pCuePoint->get());
}

// AI-generated (Claude Code). Start of AI-generated text.
// beats_to_next_cue follows a new beat grid without a track reload.
// End of AI-generated text.
TEST_F(CueControlTest, UpdatesAfterGridChange) {
    m_pQuantizeEnabled->set(0);
    auto pBeatsToNextCue = std::make_unique<ControlProxy>(m_sGroup1, "beats_to_next_cue");

    TrackPointer pTrack = createTestTrack();
    pTrack->trySetBpm(120.0);
    // 8 beats at 120 BPM, 4 beats at 60 BPM.
    const auto kHotcuePosition = mixxx::audio::FramePos(8 * 22050.0);
    pTrack->createAndAddCue(mixxx::CueType::HotCue,
            0,
            kHotcuePosition,
            mixxx::audio::kInvalidFramePos);
    loadTrack(pTrack);
    setCurrentFramePos(mixxx::audio::kStartFramePos);
    EXPECT_DOUBLE_EQ(8.0, pBeatsToNextCue->get());

    pTrack->trySetBpm(60.0);
    ProcessBuffer();
    EXPECT_DOUBLE_EQ(4.0, pBeatsToNextCue->get());
}

// AI-generated (Claude Code). Start of AI-generated text.
// beats_from_start counts whole beats from the first beat and is -1 with no track.
TEST_F(CueControlTest, BeatsFromStartFollowsPositionAndResetsOnEject) {
    auto pBeatsFromStart = std::make_unique<ControlProxy>(m_sGroup1, "beats_from_start");
    TrackPointer pTrack = createTestTrack();
    pTrack->trySetBpm(120.0);
    loadTrack(pTrack);
    setCurrentFramePos(mixxx::audio::FramePos(8 * 22050.0));
    ProcessBuffer();
    EXPECT_GE(pBeatsFromStart->get(), 8.0);
    unloadTrack();
    EXPECT_DOUBLE_EQ(-1.0, pBeatsFromStart->get());
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.

namespace {

int countHotcues(const TrackPointer& pTrack, int hotcueIndex) {
    int count = 0;
    for (const auto& pCue : pTrack->getCuePoints()) {
        if (pCue->getType() == mixxx::CueType::HotCue && pCue->getHotCue() == hotcueIndex) {
            ++count;
        }
    }
    return count;
}

const ConfigKey kCueRecallKey(QStringLiteral("[Controls]"), QStringLiteral("CueRecall"));
const ConfigKey kAutoCueKey(QStringLiteral("[Controls]"), QStringLiteral("auto_cue"));
const ConfigKey kAutoHotcueKey(QStringLiteral("[Controls]"), QStringLiteral("auto_hotcue"));

} // namespace

/// The A.HOT CUE controls of deck 1 that the tests use.
struct AutoHotcuePads {
    explicit AutoHotcuePads(const QString& group)
            : autoHotcue(kAutoHotcueKey, false, 1.0),
              hotcuesLoad(group, QStringLiteral("hotcues_load")),
              hotcue3Set(group, QStringLiteral("hotcue_3_set")),
              hotcue1Activate(group, QStringLiteral("hotcue_1_activate")),
              hotcue1Clear(group, QStringLiteral("hotcue_1_clear")) {
        for (int i = 1; i <= 3; ++i) {
            positions.push_back(std::make_unique<ControlProxy>(
                    group, QStringLiteral("hotcue_%1_position").arg(i)));
        }
    }

    static void press(ControlProxy* pControl) {
        pControl->set(1.0);
        pControl->set(0.0);
    }

    ControlPushButton autoHotcue;
    ControlProxy hotcuesLoad;
    ControlProxy hotcue3Set;
    ControlProxy hotcue1Activate;
    ControlProxy hotcue1Clear;
    std::vector<std::unique_ptr<ControlProxy>> positions;
};

constexpr auto kHotcue1Position = mixxx::audio::FramePos(1000);
constexpr auto kHotcue2Position = mixxx::audio::FramePos(2000);

TrackPointer addTwoHotcues(TrackPointer pTrack) {
    pTrack->createAndAddCue(mixxx::CueType::HotCue,
            0,
            kHotcue1Position,
            mixxx::audio::kInvalidFramePos);
    pTrack->createAndAddCue(mixxx::CueType::HotCue,
            1,
            kHotcue2Position,
            mixxx::audio::kInvalidFramePos);
    return pTrack;
}

TEST_F(CueControlTest, AutoHotcueOnLoadsCues) {
    m_pQuantizeEnabled->set(0);
    AutoHotcuePads pads(m_sGroup1);
    TrackPointer pTrack = addTwoHotcues(createTestTrack());
    loadTrack(pTrack);

    EXPECT_FRAMEPOS_EQ_CONTROL(kHotcue1Position, pads.positions[0]);
    EXPECT_FRAMEPOS_EQ_CONTROL(kHotcue2Position, pads.positions[1]);
}

TEST_F(CueControlTest, AutoHotcueOffHidesCues) {
    m_pQuantizeEnabled->set(0);
    AutoHotcuePads pads(m_sGroup1);
    pads.autoHotcue.set(0.0);
    TrackPointer pTrack = addTwoHotcues(createTestTrack());
    loadTrack(pTrack);

    EXPECT_DOUBLE_EQ(Cue::kNoPosition, pads.positions[0]->get());
    EXPECT_DOUBLE_EQ(Cue::kNoPosition, pads.positions[1]->get());
    // The track keeps its cues.
    EXPECT_EQ(1, countHotcues(pTrack, 0));
    EXPECT_EQ(1, countHotcues(pTrack, 1));
}

TEST_F(CueControlTest, HotcuesLoadAttaches) {
    m_pQuantizeEnabled->set(0);
    AutoHotcuePads pads(m_sGroup1);
    pads.autoHotcue.set(0.0);
    TrackPointer pTrack = addTwoHotcues(createTestTrack());
    loadTrack(pTrack);
    ASSERT_DOUBLE_EQ(Cue::kNoPosition, pads.positions[0]->get());

    pads.press(&pads.hotcuesLoad);

    EXPECT_FRAMEPOS_EQ_CONTROL(kHotcue1Position, pads.positions[0]);
    EXPECT_FRAMEPOS_EQ_CONTROL(kHotcue2Position, pads.positions[1]);
}

TEST_F(CueControlTest, AutoHotcueOffSetDoesNotWipe) {
    m_pQuantizeEnabled->set(0);
    AutoHotcuePads pads(m_sGroup1);
    pads.autoHotcue.set(0.0);
    TrackPointer pTrack = addTwoHotcues(createTestTrack());
    loadTrack(pTrack);
    const auto kHotcue3Position = mixxx::audio::FramePos(3000);
    setCurrentFramePos(kHotcue3Position);

    pads.press(&pads.hotcue3Set);
    // Setting a hot cue shows the other hot cues at once.
    EXPECT_FRAMEPOS_EQ_CONTROL(kHotcue1Position, pads.positions[0]);

    pads.press(&pads.hotcuesLoad);

    EXPECT_FRAMEPOS_EQ_CONTROL(kHotcue1Position, pads.positions[0]);
    EXPECT_FRAMEPOS_EQ_CONTROL(kHotcue2Position, pads.positions[1]);
    EXPECT_FRAMEPOS_EQ_CONTROL(kHotcue3Position, pads.positions[2]);
    EXPECT_EQ(1, countHotcues(pTrack, 0));
    EXPECT_EQ(1, countHotcues(pTrack, 1));
    EXPECT_EQ(1, countHotcues(pTrack, 2));
}

TEST_F(CueControlTest, AutoHotcueOffActivateUsesHiddenCue) {
    m_pQuantizeEnabled->set(0);
    AutoHotcuePads pads(m_sGroup1);
    pads.autoHotcue.set(0.0);
    TrackPointer pTrack = addTwoHotcues(createTestTrack());
    loadTrack(pTrack);
    setCurrentFramePos(mixxx::audio::FramePos(5000));

    // A hidden pad does not make a new cue: the pad shows the cues, then acts
    // on the cue that the track has at that number.
    pads.press(&pads.hotcue1Activate);
    ProcessBuffer();

    EXPECT_FRAMEPOS_EQ_CONTROL(kHotcue1Position, pads.positions[0]);
    EXPECT_FRAMEPOS_EQ_CONTROL(kHotcue2Position, pads.positions[1]);
    EXPECT_EQ(1, countHotcues(pTrack, 0));
}

TEST_F(CueControlTest, AutoHotcueOffClearOnlyShows) {
    m_pQuantizeEnabled->set(0);
    AutoHotcuePads pads(m_sGroup1);
    pads.autoHotcue.set(0.0);
    TrackPointer pTrack = addTwoHotcues(createTestTrack());
    loadTrack(pTrack);

    // A clear on a hidden pad only shows the cues: it does not delete a cue
    // that the user cannot see.
    pads.press(&pads.hotcue1Clear);

    EXPECT_EQ(1, countHotcues(pTrack, 0));
    EXPECT_FRAMEPOS_EQ_CONTROL(kHotcue1Position, pads.positions[0]);
    EXPECT_FRAMEPOS_EQ_CONTROL(kHotcue2Position, pads.positions[1]);

    // When the cues show, the next clear operates as usual.
    pads.press(&pads.hotcue1Clear);

    EXPECT_EQ(0, countHotcues(pTrack, 0));
    EXPECT_DOUBLE_EQ(Cue::kNoPosition, pads.positions[0]->get());
    EXPECT_FRAMEPOS_EQ_CONTROL(kHotcue2Position, pads.positions[1]);
}

TEST_F(CueControlTest, AutoHotcueOffNextTrackHidden) {
    m_pQuantizeEnabled->set(0);
    AutoHotcuePads pads(m_sGroup1);
    pads.autoHotcue.set(0.0);
    loadTrack(addTwoHotcues(createTestTrack()));
    pads.press(&pads.hotcuesLoad);
    ASSERT_EQ(kHotcue1Position,
            mixxx::audio::FramePos::fromEngineSamplePosMaybeInvalid(
                    pads.positions[0]->get()));

    // hotcues_load acts on the loaded track only.
    loadTrack(addTwoHotcues(createTestTrack()));
    EXPECT_DOUBLE_EQ(Cue::kNoPosition, pads.positions[0]->get());
}

class CueControlAutoCueTest : public MixxxTest {};

TEST_F(CueControlAutoCueTest, StartsFromCueRecall) {
    config()->setValue(kCueRecallKey, SeekOnLoadMode::FirstSound);
    {
        LoadSettingsControls controls(config());
        EXPECT_DOUBLE_EQ(1.0, ControlObject::get(kAutoCueKey));
    }
    config()->setValue(kCueRecallKey, SeekOnLoadMode::IntroStart);
    {
        LoadSettingsControls controls(config());
        EXPECT_DOUBLE_EQ(0.0, ControlObject::get(kAutoCueKey));
    }
}

TEST_F(CueControlAutoCueTest, WritesCueRecall) {
    config()->setValue(kCueRecallKey, SeekOnLoadMode::IntroStart);
    LoadSettingsControls controls(config());
    ControlProxy autoCue(kAutoCueKey);

    autoCue.set(1.0);
    EXPECT_EQ(SeekOnLoadMode::FirstSound,
            config()->getValue(kCueRecallKey, SeekOnLoadMode::IntroStart));
    autoCue.set(0.0);
    EXPECT_EQ(SeekOnLoadMode::MainCue,
            config()->getValue(kCueRecallKey, SeekOnLoadMode::IntroStart));

    // 0 keeps a value from the deck preferences that is not First sound.
    autoCue.set(1.0);
    config()->setValue(kCueRecallKey, SeekOnLoadMode::Beginning);
    autoCue.set(0.0);
    EXPECT_EQ(SeekOnLoadMode::Beginning,
            config()->getValue(kCueRecallKey, SeekOnLoadMode::IntroStart));
}

TEST_F(CueControlAutoCueTest, TogglePushesFlipTheSettings) {
    config()->setValue(kCueRecallKey, SeekOnLoadMode::IntroStart);
    LoadSettingsControls controls(config());
    ControlProxy autoCueToggle(QStringLiteral("[Controls]"), QStringLiteral("auto_cue_toggle"));
    ControlProxy autoHotcueToggle(
            QStringLiteral("[Controls]"), QStringLiteral("auto_hotcue_toggle"));

    // A push (1 then 0, as the skin's right button sends) flips the value once.
    autoHotcueToggle.set(1.0);
    autoHotcueToggle.set(0.0);
    EXPECT_DOUBLE_EQ(0.0, ControlObject::get(kAutoHotcueKey));
    autoHotcueToggle.set(1.0);
    autoHotcueToggle.set(0.0);
    EXPECT_DOUBLE_EQ(1.0, ControlObject::get(kAutoHotcueKey));

    autoCueToggle.set(1.0);
    autoCueToggle.set(0.0);
    EXPECT_DOUBLE_EQ(1.0, ControlObject::get(kAutoCueKey));
    EXPECT_EQ(SeekOnLoadMode::FirstSound,
            config()->getValue(kCueRecallKey, SeekOnLoadMode::IntroStart));
    autoCueToggle.set(1.0);
    autoCueToggle.set(0.0);
    EXPECT_DOUBLE_EQ(0.0, ControlObject::get(kAutoCueKey));
    EXPECT_EQ(SeekOnLoadMode::MainCue,
            config()->getValue(kCueRecallKey, SeekOnLoadMode::IntroStart));
}

TEST_F(CueControlAutoCueTest, AutoHotcueDefaultsOn) {
    LoadSettingsControls controls(config());
    EXPECT_DOUBLE_EQ(1.0, ControlObject::get(kAutoHotcueKey));
}

// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Tests for the rekordbox deck settings Memory Cue Call Lock and Load Setting
// (start at the memory or hot cue nearest the start of the track).

namespace {
// SeekOnLoadMode::NearestCue
constexpr int kSeekOnLoadNearestCue = 5;
constexpr auto kMemoryCue1 = mixxx::audio::FramePos(44100);
constexpr auto kMemoryCue2 = mixxx::audio::FramePos(88200);
} // namespace

class CueControlDeckSettingsTest : public CueControlTest {
  protected:
    void SetUp() override {
        CueControlTest::SetUp();
        m_pLoadSettings = std::make_unique<LoadSettingsControls>(config());
        m_pCallLock = std::make_unique<ControlProxy>(QStringLiteral("[App]"),
                QStringLiteral("memory_cue_call_lock"),
                nullptr,
                ControlFlag::AllowMissingOrInvalid);
        m_pPlay = std::make_unique<ControlProxy>(m_sGroup1, "play");
        m_pMemoryCueNext = std::make_unique<ControlProxy>(m_sGroup1, "memory_cue_next");
        m_pMemoryCuePrev = std::make_unique<ControlProxy>(m_sGroup1, "memory_cue_prev");
        m_pMemoryCue2Activate =
                std::make_unique<ControlProxy>(m_sGroup1, "memory_cue_2_activate");
        m_pQuantizeEnabled->set(0);
    }

    void TearDown() override {
        m_pLoadSettings.reset();
        CueControlTest::TearDown();
    }

    void loadTrackWithMemoryCues() {
        TrackPointer pTrack = createTestTrack();
        for (const auto position : {kMemoryCue1, kMemoryCue2}) {
            pTrack->createAndAddCue(mixxx::CueType::MemoryCue,
                    Cue::kNoHotCue,
                    position,
                    mixxx::audio::kInvalidFramePos);
        }
        loadTrack(pTrack);
        setCurrentFramePos(mixxx::audio::kStartFramePos);
    }

    static void push(const std::unique_ptr<ControlProxy>& pControl) {
        pControl->set(1);
        pControl->set(0);
    }

    std::unique_ptr<LoadSettingsControls> m_pLoadSettings;
    std::unique_ptr<ControlProxy> m_pCallLock;
    std::unique_ptr<ControlProxy> m_pPlay;
    std::unique_ptr<ControlProxy> m_pMemoryCueNext;
    std::unique_ptr<ControlProxy> m_pMemoryCuePrev;
    std::unique_ptr<ControlProxy> m_pMemoryCue2Activate;
};

TEST_F(CueControlDeckSettingsTest, MemoryCueCallLockDefaultsOff) {
    ASSERT_TRUE(m_pCallLock->valid());
    EXPECT_DOUBLE_EQ(0.0, m_pCallLock->get());
}

TEST_F(CueControlDeckSettingsTest, MemoryCueCallLockBlocksWhilePlaying) {
    ASSERT_TRUE(m_pCallLock->valid());
    loadTrackWithMemoryCues();
    m_pCallLock->set(1);
    m_pPlay->set(1);
    ProcessBuffer();
    push(m_pMemoryCueNext);
    ProcessBuffer();
    EXPECT_LT(getCurrentFramePos(), kMemoryCue1);
    push(m_pMemoryCue2Activate);
    ProcessBuffer();
    EXPECT_LT(getCurrentFramePos(), kMemoryCue1);
    // The deck plays on.
    EXPECT_DOUBLE_EQ(1.0, m_pPlay->get());
}

TEST_F(CueControlDeckSettingsTest, MemoryCueCallLockAllowsWhilePaused) {
    loadTrackWithMemoryCues();
    m_pCallLock->set(1);
    push(m_pMemoryCueNext);
    ProcessBuffer();
    EXPECT_FRAMEPOS_EQ(kMemoryCue1, getCurrentFramePos());
}

TEST_F(CueControlDeckSettingsTest, MemoryCueCallLockOffAllowsWhilePlaying) {
    loadTrackWithMemoryCues();
    m_pCallLock->set(0);
    m_pPlay->set(1);
    ProcessBuffer();
    push(m_pMemoryCueNext);
    ProcessBuffer();
    EXPECT_GE(getCurrentFramePos(), kMemoryCue1);
    EXPECT_LT(getCurrentFramePos(), kMemoryCue2);
}

TEST_F(CueControlTest, SeekOnLoadNearestCuePicksEarliest) {
    config()->set(ConfigKey("[Controls]", "CueRecall"), ConfigValue(kSeekOnLoadNearestCue));
    m_pQuantizeEnabled->set(0);
    TrackPointer pTrack = createTestTrack();
    pTrack->setMainCuePosition(mixxx::audio::FramePos(300));
    pTrack->createAndAddCue(mixxx::CueType::HotCue,
            0,
            mixxx::audio::FramePos(132300),
            mixxx::audio::kInvalidFramePos);
    pTrack->createAndAddCue(mixxx::CueType::HotCue,
            1,
            mixxx::audio::FramePos(88200),
            mixxx::audio::kInvalidFramePos);
    pTrack->createAndAddCue(mixxx::CueType::MemoryCue,
            Cue::kNoHotCue,
            mixxx::audio::FramePos(66150),
            mixxx::audio::kInvalidFramePos);
    loadTrack(pTrack);
    EXPECT_FRAMEPOS_EQ(mixxx::audio::FramePos(66150), getCurrentFramePos());
}

TEST_F(CueControlTest, SeekOnLoadNearestCueFallsBackToMainCue) {
    config()->set(ConfigKey("[Controls]", "CueRecall"), ConfigValue(kSeekOnLoadNearestCue));
    m_pQuantizeEnabled->set(0);
    TrackPointer pTrack = createTestTrack();
    pTrack->setMainCuePosition(mixxx::audio::FramePos(300));
    loadTrack(pTrack);
    EXPECT_FRAMEPOS_EQ(mixxx::audio::FramePos(300), getCurrentFramePos());
}
// End of AI-generated text.

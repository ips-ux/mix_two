// AI-generated (Claude Code). Start of AI-generated text.
#include <gtest/gtest.h>

#include <QFile>
#include <QTemporaryDir>
#include <QThread>
#include <algorithm>
#include <cmath>

#include "control/controlobject.h"
#include "engine/cachingreader/cachingreaderchunk.h"
#include "engine/channels/enginedeck.h"
#include "engine/enginebuffer.h"
#include "test/signalpathtest.h"
#include "track/track.h"
#include "util/math.h"

namespace {

/// Mix Two: clicks at jumps. Renders the test tone through the real engine
/// and checks the largest step between two output samples around an event.
///
/// The bound: a steady tone of peak A never steps more than its own largest
/// step s (measured on steady buffers). A linear crossfade of two such tones
/// over N frames adds at most 2A / N per frame. So a clean event stays below
/// 1.2 s + 2A / N (20 % margin on s); a hard cut steps up to 2A.
class EngineBufferContinuityTest : public BaseSignalPathTest {
  protected:
    static constexpr int kToneSampleRate = 44100;
    static constexpr double kToneHz = 441.0; // a period of 100 frames
    static constexpr double kToneAmplitude = 0.5;
    static constexpr int kToneSeconds = 20;

    /// A stereo 16-bit sine as the test track: its steps are small, so a cut
    /// stands out (the shared test tone steps almost as much as its peak).
    void SetUp() override {
        BaseSignalPathTest::SetUp();
        ASSERT_TRUE(m_dir.isValid());
        const QString path = m_dir.filePath(QStringLiteral("tone441.wav"));
        ASSERT_TRUE(writeTone(path));
        loadTrack(m_pMixerDeck1.get(), TrackPointer(Track::newTemporary(path)));
    }

    static bool writeTone(const QString& path) {
        const quint32 frames = kToneSampleRate * kToneSeconds;
        QByteArray data;
        data.reserve(static_cast<int>(frames * 4 + 44));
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
        u16(1); // PCM
        u16(2);
        u32(kToneSampleRate);
        u32(kToneSampleRate * 4);
        u16(4);
        u16(16);
        data.append("data");
        u32(frames * 4);
        for (quint32 n = 0; n < frames; ++n) {
            const double x = kToneAmplitude *
                    std::sin(2.0 * M_PI * kToneHz * n / kToneSampleRate);
            const auto s = static_cast<qint16>(std::lround(x * 32767.0));
            u16(static_cast<quint16>(s));
            u16(static_cast<quint16>(s));
        }
        QFile file(path);
        return file.open(QFile::WriteOnly) && file.write(data) == data.size();
    }

    QTemporaryDir m_dir;
    void set(const char* name, double value) {
        ControlObject::set(ConfigKey(m_sGroup1, QString::fromLatin1(name)), value);
    }
    double pos() const {
        return m_pChannel1->getEngineBuffer()->getPlayPos().value();
    }
    double framesPerBuffer() const {
        return kProcessBufferSize / 2.0 *
                ControlObject::get(ConfigKey(m_sGroup1, QStringLiteral("track_samplerate"))) /
                ControlObject::get(ConfigKey(QStringLiteral("[App]"),
                        QStringLiteral("samplerate")));
    }

    /// Processes one buffer; returns its largest step (with the previous
    /// buffer's last frame) and its peak.
    double processStep(double* pPeak = nullptr) {
        ProcessBuffer();
        const auto buffer = m_pEngineMixer->getMainBuffer().first(kProcessBufferSize);
        double step = 0.0;
        double peak = 0.0;
        for (std::size_t i = 0; i + 1 < buffer.size(); i += 2) {
            for (int c = 0; c < 2; ++c) {
                const double x = buffer[i + c];
                if (m_haveLast) {
                    step = std::max(step, std::fabs(x - m_last[c]));
                }
                m_last[c] = x;
                peak = std::max(peak, std::fabs(x));
            }
            m_haveLast = true;
        }
        if (pPeak) {
            *pPeak = peak;
        }
        return step;
    }

    /// Starts the deck at the start of the track, with the track in the cache.
    void playFromStart() {
        set("play", 1.0);
        // The reader thread can be slower than this loop, which does not wait
        // for a sound card: load the part of the track that the tests play.
        constexpr int kPreloadChunks = 24; // 4.4 s
        for (int chunk = 0; chunk < kPreloadChunks; ++chunk) {
            bool loaded = false;
            for (int i = 0; i < 2000 && !loaded; ++i) {
                m_pChannel1->getEngineBuffer()->queueNewPlaypos(
                        mixxx::audio::FramePos(chunk * CachingReaderChunk::kFrames + 1024.0),
                        EngineBuffer::SEEK_EXACT);
                processStep(); // has the end of the sound before the jump
                double soundPeak = 0.0;
                processStep(&soundPeak);
                loaded = soundPeak > 0.01;
                if (!loaded) {
                    QThread::msleep(1);
                }
            }
            EXPECT_TRUE(loaded) << "chunk " << chunk;
        }
        // The same track position on each computer.
        m_pChannel1->getEngineBuffer()->queueNewPlaypos(
                mixxx::audio::kStartFramePos, EngineBuffer::SEEK_EXACT);
    }

    /// Plays and measures the steady tone; returns the bound for an event.
    double playAndCalibrate() {
        playFromStart();
        for (int i = 0; i < 20; ++i) {
            processStep();
        }
        double steadyStep = 0.0;
        double peak = 0.0;
        for (int i = 0; i < 20; ++i) {
            double bufferPeak = 0.0;
            steadyStep = std::max(steadyStep, processStep(&bufferPeak));
            peak = std::max(peak, bufferPeak);
        }
        EXPECT_GT(peak, 0.01) << "the test tone must be audible";
        m_peak = peak;
        m_steadyStep = steadyStep;
        return 1.2 * steadyStep + 2.0 * peak / (kProcessBufferSize / 2.0);
    }

    /// The largest step over `buffers` buffers.
    double maxStep(int buffers) {
        double step = 0.0;
        for (int i = 0; i < buffers; ++i) {
            step = std::max(step, processStep());
        }
        return step;
    }

    double m_last[2] = {0.0, 0.0};
    bool m_haveLast = false;
    double m_peak = 0.0;
    double m_steadyStep = 0.0;
};

TEST_F(EngineBufferContinuityTest, TheBoundCatchesAHardCut) {
    // The detector is only useful if a cut between two tone samples can
    // exceed it: the bound must be well below the tone's peak.
    const double bound = playAndCalibrate();
    EXPECT_LT(bound, 0.5 * m_peak);
}

TEST_F(EngineBufferContinuityTest, AJumpWhilePlayingHasNoStep) {
    const double bound = playAndCalibrate();
    // A whole number of tone periods away plus 37 frames: a hard cut here
    // would step by about 0.9 of the peak.
    m_pChannel1->getEngineBuffer()->queueNewPlaypos(
            mixxx::audio::FramePos(std::floor(pos() + 44100.0 + 37.0)),
            EngineBuffer::SEEK_EXACT);
    EXPECT_LT(maxStep(3), bound);
}

TEST_F(EngineBufferContinuityTest, LoopWrapsHaveNoStepAndKeepTime) {
    const double bound = playAndCalibrate();
    // A loop length that is not a whole number of tone periods.
    const double start = std::floor(pos()) - 100.0;
    const double length = 10007.0;
    set("loop_start_position", start * 2.0);
    set("loop_end_position", (start + length) * 2.0);
    set("reloop_toggle", 1.0);
    set("reloop_toggle", 0.0);
    processStep();
    const double first = pos();
    const int buffers = 100; // about 5 wraps
    EXPECT_LT(maxStep(buffers), bound);
    const double expected =
            start + std::fmod(first - start + buffers * framesPerBuffer(), length);
    EXPECT_NEAR(expected, pos(), 2.0);
}

TEST_F(EngineBufferContinuityTest, ReverseOnAndOffHaveNoStep) {
    const double bound = playAndCalibrate();
    set("reverse", 1.0);
    EXPECT_LT(maxStep(3), bound);
    maxStep(10);
    set("reverse", 0.0);
    EXPECT_LT(maxStep(3), bound);
}

TEST_F(EngineBufferContinuityTest, SlipReturnHasNoStep) {
    set("slip_enabled", 1.0);
    const double bound = playAndCalibrate();
    ASSERT_TRUE(m_pChannel1->getEngineBuffer()->getSlipPos().isValid());
    set("reverse", 1.0);
    maxStep(20);
    set("reverse", 0.0); // the reverse ends: back to the background
    EXPECT_LT(maxStep(4), bound);
    EXPECT_DOUBLE_EQ(1.0, ControlObject::get(ConfigKey(m_sGroup1, "slip_enabled")));
}

TEST_F(EngineBufferContinuityTest, PauseAndPlayHaveNoStep) {
    const double bound = playAndCalibrate();
    set("play", 0.0);
    EXPECT_LT(maxStep(3), bound);
    maxStep(5);
    set("play", 1.0);
    EXPECT_LT(maxStep(3), bound);
}

TEST_F(EngineBufferContinuityTest, KeylockOnAndOffHaveNoStep) {
    set("rate", 0.5);
    const double bound = playAndCalibrate();
    set("keylock", 1.0);
    EXPECT_LT(maxStep(3), bound);
    maxStep(20);
    set("keylock", 0.0);
    EXPECT_LT(maxStep(3), bound);
}

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the vinyl brake and start ([ChannelN],vinyl_brake_time and
// vinyl_start_time). A ramp only lowers the speed, so the steady bound at
// full speed holds for every buffer of it.
TEST_F(EngineBufferContinuityTest, ABrakeAndItsEndHaveNoStep) {
    set("vinyl_brake_time", 0.3);
    const double bound = playAndCalibrate();
    set("play", 0.0);
    EXPECT_LT(maxStep(40), bound); // 26 buffers of brake, then the stop
    EXPECT_LT(maxStep(5), bound);
}

TEST_F(EngineBufferContinuityTest, AStartRampHasNoStep) {
    set("vinyl_start_time", 0.3);
    const double bound = playAndCalibrate();
    // From here the ramp ends between two track frames. At speed 1.0 the
    // linear scaler of Mixxx drops that fraction (do_copy()), which adds less
    // than one steady step, one time.
    maxStep(2);
    set("play", 0.0);
    maxStep(10);
    set("play", 1.0);
    EXPECT_LT(maxStep(40), bound + m_steadyStep);
}

TEST_F(EngineBufferContinuityTest, RampsWithKeylockHaveNoStep) {
    // A ramp runs on the vinyl scaler; key lock takes over after a start
    // ramp and hands over at the start of a brake.
    set("rate", 0.5);
    set("keylock", 1.0);
    set("vinyl_brake_time", 0.3);
    set("vinyl_start_time", 0.3);
    const double bound = playAndCalibrate();
    set("play", 0.0);
    EXPECT_LT(maxStep(40), bound);
    set("play", 1.0);
    EXPECT_LT(maxStep(40), bound);
}

TEST_F(EngineBufferContinuityTest, CueDuringABrakeHasNoStep) {
    set("vinyl_brake_time", 2.0);
    const double bound = playAndCalibrate();
    set("play", 0.0);
    maxStep(10);
    m_pChannel1->getEngineBuffer()->queueNewPlaypos(
            mixxx::audio::FramePos(1037.0), EngineBuffer::SEEK_EXACT);
    EXPECT_LT(maxStep(5), bound);
    EXPECT_DOUBLE_EQ(1037.0, pos());
}

TEST_F(EngineBufferContinuityTest, HotCueDuringABrakeHasNoStep) {
    set("vinyl_brake_time", 2.0);
    const double bound = playAndCalibrate();
    set("play", 0.0);
    maxStep(10);
    m_pChannel1->getEngineBuffer()->queueNewPlaypos(
            mixxx::audio::FramePos(1037.0), EngineBuffer::SEEK_EXACT);
    set("play", 1.0);
    EXPECT_LT(maxStep(5), bound);
}

TEST_F(EngineBufferContinuityTest, PlayDuringABrakeHasNoStep) {
    set("vinyl_brake_time", 2.0);
    const double bound = playAndCalibrate();
    set("play", 0.0);
    maxStep(30);
    set("play", 1.0);
    EXPECT_LT(maxStep(5), bound);
}

TEST_F(EngineBufferContinuityTest, ABrakeInsideALoopStaysInTheLoop) {
    set("vinyl_brake_time", 1.0);
    const double bound = playAndCalibrate();
    const double start = std::floor(pos()) - 100.0;
    const double length = 10007.0;
    set("loop_start_position", start * 2.0);
    set("loop_end_position", (start + length) * 2.0);
    set("reloop_toggle", 1.0);
    set("reloop_toggle", 0.0);
    maxStep(2);
    set("play", 0.0);
    for (int i = 0; i < 100; ++i) {
        EXPECT_LT(processStep(), bound) << "buffer " << i;
        EXPECT_GE(pos(), start - 1.0);
        EXPECT_LT(pos(), start + length + 1.0);
    }
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Why every key lock engine measured -0.36 dB at -8 % tempo: the vinyl
// speed gain of the pregain stage (log10(4 speed + 1) / log10(5), capped at
// 0 dB) also runs below speed 1 when key lock is on and nothing scratches.
// This pins today's level; it is not a fault of the key lock engines.
TEST_F(EngineBufferContinuityTest, SlowTempoLowersTheLevelByTheVinylSpeedGain) {
    const auto rms = [this](int buffers) {
        double sum = 0.0;
        int n = 0;
        for (int i = 0; i < buffers; ++i) {
            processStep();
            const auto buffer = m_pEngineMixer->getMainBuffer().first(kProcessBufferSize);
            for (const CSAMPLE x : buffer) {
                sum += static_cast<double>(x) * x;
                ++n;
            }
        }
        return std::sqrt(sum / n);
    };
    ControlObject::set(ConfigKey(QStringLiteral("[App]"), QStringLiteral("keylock_engine")), 0.0);
    set("keylock", 1.0);
    playFromStart();
    rms(20);
    const double reference = rms(100); // 100 buffers: 512 whole periods
    const double rateRange = ControlObject::get(ConfigKey(m_sGroup1, "rateRange"));
    const double rateDir = ControlObject::get(ConfigKey(m_sGroup1, "rate_dir"));
    set("rate", -0.08 / (rateRange * rateDir));
    rms(40);
    const double slow = rms(100);
    const double expectedDb = 20.0 * std::log10(std::log10(0.92 * 4.0 + 1.0) / std::log10(5.0));
    EXPECT_NEAR(-0.364, expectedDb, 0.001);
    EXPECT_NEAR(expectedDb, 20.0 * std::log10(slow / reference), 0.02);
}
// End of AI-generated text.

TEST_F(EngineBufferContinuityTest, ScratchAlgorithmChangeHasNoStep) {
    const ConfigKey algorithm(QStringLiteral("[App]"), QStringLiteral("scratch_algorithm"));
    const double bound = playAndCalibrate();
    ControlObject::set(algorithm, ControlObject::get(algorithm) > 0 ? 0.0 : 1.0);
    EXPECT_LT(maxStep(3), bound);
}

} // namespace
// End of AI-generated text.

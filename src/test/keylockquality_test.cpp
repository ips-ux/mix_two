// AI-generated (Claude Code). Start of AI-generated text.
#include <gtest/gtest.h>

#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

#include "control/controlobject.h"
#include "engine/channels/enginedeck.h"
#include "engine/enginebuffer.h"
#ifdef __RUBBERBAND__
#include "engine/bufferscalers/enginebufferscalerubberband.h"
#endif
#include "test/signalpathtest.h"
#include "track/track.h"
#include "util/math.h"

namespace {

/// Mix Two: key lock (Master Tempo) and key shift quality of each key lock
/// engine, measured through the real engine on a 441 Hz tone, and printed
/// as a table: pitch error in cents, level change in dB, onset delay in
/// frames, engine time per 512-frame buffer. The test asserts only what
/// shows that the measurement works (the plain reference, and each key
/// shift within 50 cents of its target); the numbers are for the choice
/// of the default, which this test does not change.
class KeylockQualityTest : public BaseSignalPathTest {
  protected:
    static constexpr int kRate = 44100;
    static constexpr double kToneHz = 441.0;
    static constexpr int kSettleBuffers = 40;
    static constexpr int kMeasureBuffers = 100;

    void SetUp() override {
        BaseSignalPathTest::SetUp();
        ASSERT_TRUE(m_dir.isValid());
        const QString path = m_dir.filePath(QStringLiteral("tone441.wav"));
        ASSERT_TRUE(writeTone(path, 30));
        loadTrack(m_pMixerDeck1.get(), TrackPointer(Track::newTemporary(path)));
    }

    static bool writeTone(const QString& path, int seconds) {
        const quint32 frames = kRate * seconds;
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
            const double x = 0.5 * std::sin(2.0 * M_PI * kToneHz * n / kRate);
            const auto s = static_cast<qint16>(std::lround(x * 32767.0));
            u16(static_cast<quint16>(s));
            u16(static_cast<quint16>(s));
        }
        QFile file(path);
        return file.open(QFile::WriteOnly) && file.write(data) == data.size();
    }

    struct Result {
        double hz = 0.0;
        double rms = 0.0;
        double onsetFrames = 0.0;
        double microsPerBuffer = 0.0;
    };

    void set(const char* name, double value) {
        ControlObject::set(ConfigKey(m_sGroup1, QString::fromLatin1(name)), value);
    }

    /// Plays from the track start with the given settings and measures.
    Result measure(bool keylock, double rate, double semitones) {
        set("play", 0.0);
        set("keylock", keylock ? 1.0 : 0.0);
        set("rate", rate);
        set("pitch", semitones);
        m_pChannel1->getEngineBuffer()->queueNewPlaypos(
                mixxx::audio::kStartFramePos, EngineBuffer::SEEK_EXACT);
        for (int i = 0; i < 4; ++i) {
            QTest::qSleep(2);
            ProcessBuffer();
        }
        set("play", 1.0);
        std::vector<float> left;
        left.reserve((kSettleBuffers + kMeasureBuffers) * kProcessBufferSize / 2);
        double micros = 0.0;
        for (int i = 0; i < kSettleBuffers + kMeasureBuffers; ++i) {
            QTest::qSleep(2); // let the reader keep up
            const auto t0 = std::chrono::steady_clock::now();
            ProcessBuffer();
            const auto t1 = std::chrono::steady_clock::now();
            if (i >= kSettleBuffers) {
                micros += std::chrono::duration<double, std::micro>(t1 - t0).count();
            }
            const auto buffer = m_pEngineMixer->getMainBuffer().first(kProcessBufferSize);
            for (std::size_t n = 0; n < buffer.size(); n += 2) {
                left.push_back(buffer[n]);
            }
        }
        set("play", 0.0);
        Result result;
        result.microsPerBuffer = micros / kMeasureBuffers;
        const std::size_t first = static_cast<std::size_t>(kSettleBuffers) *
                kProcessBufferSize / 2;
        // Onset: the first sample above a tenth of the later peak.
        double peak = 0.0;
        for (std::size_t n = first; n < left.size(); ++n) {
            peak = std::max(peak, static_cast<double>(std::fabs(left[n])));
        }
        for (std::size_t n = 0; n < left.size(); ++n) {
            if (std::fabs(left[n]) > 0.1 * peak) {
                result.onsetFrames = static_cast<double>(n);
                break;
            }
        }
        // Frequency from the rising zero crossings (interpolated).
        double firstCrossing = -1.0;
        double lastCrossing = -1.0;
        int crossings = 0;
        double sumSquares = 0.0;
        for (std::size_t n = first; n < left.size(); ++n) {
            sumSquares += static_cast<double>(left[n]) * left[n];
            if (n > first && left[n - 1] < 0.0f && left[n] >= 0.0f) {
                const double t = static_cast<double>(n - 1) +
                        left[n - 1] / (left[n - 1] - left[n]);
                if (firstCrossing < 0.0) {
                    firstCrossing = t;
                }
                lastCrossing = t;
                ++crossings;
            }
        }
        result.rms = std::sqrt(sumSquares / static_cast<double>(left.size() - first));
        if (crossings > 1) {
            result.hz = (crossings - 1) * kRate / (lastCrossing - firstCrossing);
        }
        return result;
    }

    QTemporaryDir m_dir;
};

TEST_F(KeylockQualityTest, PrintTheTable) {
    // About 100 s with all engines: run it on purpose only.
    if (qEnvironmentVariableIsEmpty("MIXTWO_KEYLOCK_TABLE")) {
        GTEST_SKIP() << "set MIXTWO_KEYLOCK_TABLE=1 to measure the key lock engines";
    }
    const ConfigKey engineKey(QStringLiteral("[App]"), QStringLiteral("keylock_engine"));
    const double rateRange = ControlObject::get(ConfigKey(m_sGroup1, "rateRange"));
    const double rateDir = ControlObject::get(ConfigKey(m_sGroup1, "rate_dir"));
    ASSERT_GT(rateRange, 0.0);
    // The slider value for a tempo change in percent.
    const auto sliderFor = [&](double percent) {
        return percent / 100.0 / (rateRange * rateDir);
    };

    // The reference: no key lock, no tempo change.
    const Result reference = measure(false, 0.0, 0.0);
    ASSERT_GT(reference.hz, 0.0);
    EXPECT_NEAR(0.0, 1200.0 * std::log2(reference.hz / kToneHz), 0.5);
    ASSERT_GT(reference.rms, 0.01);

    struct Engine {
        int index;
        const char* name;
        bool available;
    };
    std::vector<Engine> engines = {{0, "SoundTouch", true}};
#ifdef __RUBBERBAND__
    const bool finer = EngineBufferScaleRubberBand::isEngineFinerAvailable();
    engines.push_back({1, "RubberBand R2 (faster)", true});
    engines.push_back({2, "RubberBand R3 (finer)", finer});
    engines.push_back({3, "RubberBand R3 short window", finer});
#endif
    struct Case {
        double tempoPercent;
        double semitones;
    };
    const std::vector<Case> cases = {
            {-8.0, 0.0}, {8.0, 0.0}, {16.0, 0.0},
            {0.0, 1.0}, {0.0, -1.0}, {0.0, 3.0}, {0.0, -3.0}, {0.0, 6.0}, {0.0, -6.0}};

    std::printf("\nKEYLOCK TABLE (441 Hz tone, %d-frame buffers, reference %.1f us/buffer)\n",
            kProcessBufferSize / 2,
            reference.microsPerBuffer);
    std::printf("| Engine | Tempo %% | Key st | Pitch error cents | Level dB | "
                "Onset delay frames | us/buffer |\n");
    std::printf("|---|---|---|---|---|---|---|\n");
    for (const Engine& engine : engines) {
        if (!engine.available) {
            std::printf("| %s | - | - | not in this build | - | - | - |\n", engine.name);
            continue;
        }
        ControlObject::set(engineKey, engine.index);
        for (const Case& c : cases) {
            const Result r = measure(true, sliderFor(c.tempoPercent), c.semitones);
            const double target = kToneHz * std::pow(2.0, c.semitones / 12.0);
            const double cents = r.hz > 0.0 ? 1200.0 * std::log2(r.hz / target) : 9999.0;
            const double db = 20.0 * std::log10(std::max(r.rms, 1e-9) / reference.rms);
            std::printf("| %s | %+.0f | %+.0f | %+.2f | %+.2f | %.0f | %.1f |\n",
                    engine.name,
                    c.tempoPercent,
                    c.semitones,
                    cents,
                    db,
                    r.onsetFrames - reference.onsetFrames,
                    r.microsPerBuffer);
            EXPECT_LT(std::fabs(cents), 50.0)
                    << engine.name << " tempo " << c.tempoPercent << " key " << c.semitones;
        }
    }
    std::fflush(stdout);
    ControlObject::set(engineKey, 0.0);
}

} // namespace
// End of AI-generated text.

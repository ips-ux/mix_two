// AI-generated (Claude Code). Start of AI-generated text.
// Timing tests of the Mix Two echo BEAT FX with an insert in the feedback
// path (HPF / LPF / BPF / CRUSH ECHO, UP / DOWN ECHO, SPIRAL UP / DOWN): each
// repeat must come on the beat. An insert with a latency (the pitch shifter)
// must not make repeat n come n times that latency late.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "effects/backends/builtin/beatfxfilterechoeffect.h"
#include "test/beatfxtestrig.h"

namespace {

using beatfxtest::Rig;

constexpr int kSampleRate = 48000;
// A 1 kHz tone burst of 5 ms with a Hann envelope: it passes all the
// inserts (the filters have 1 to 1.5 kHz corners).
constexpr double kBurstSeconds = 0.005;
constexpr double kBurstHz = 1000.0;

struct Timing {
    // The largest |error| of the energy centre of repeats 1 to 4, in ms.
    double worstMs;
};

// The energy centre of the left channel in frames [from, to), in seconds.
double energyCentre(const std::vector<float>& heard, int from, int to) {
    double energy = 0;
    double moment = 0;
    const int frames = static_cast<int>(heard.size() / 2);
    for (int f = std::max(0, from); f < std::min(frames, to); ++f) {
        const double e = static_cast<double>(heard[f * 2]) * heard[f * 2];
        energy += e;
        moment += e * f;
    }
    return energy > 0 ? moment / energy / kSampleRate : -1.0;
}

// BEAT step `beatIndex` (9 steps: 0 = 1/16, 1 = 1/8, 2 = 1/4, 3 = 1/2,
// 4 = 1 beat) at `bpm`, full LEVEL/DEPTH: the burst at the start, then
// silence. Returns the worst timing error of repeats 1 to 4.
template<class Effect>
Timing repeatTiming(double bpm, int beatIndex) {
    const double beatSeconds = 60.0 / bpm;
    const double repeatSeconds = beatfx::beatFraction(beatIndex) * beatSeconds;
    Rig<Effect> rig(beatIndex, 1.0, kSampleRate);
    rig.setBeatLength(beatSeconds);
    const int n = rig.bufferFrames();
    const int burstFrames = static_cast<int>(kBurstSeconds * kSampleRate);
    const int totalFrames = static_cast<int>((4.6 * repeatSeconds + 0.05) * kSampleRate);
    std::vector<float> heard;
    std::vector<float> in(rig.samplesPerBuffer());
    for (int start = 0; start < totalFrames; start += n) {
        for (int f = 0; f < n; ++f) {
            const int frame = start + f;
            float v = 0;
            if (frame < burstFrames) {
                const double w = std::sin(M_PI * frame / (burstFrames - 1));
                v = static_cast<float>(
                        0.5 * w * w * std::sin(2 * M_PI * kBurstHz * frame / kSampleRate));
            }
            in[f * 2] = v;
            in[f * 2 + 1] = v;
        }
        const auto& out = rig.run(in.data(),
                start == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        heard.insert(heard.end(), out.begin(), out.end());
    }
    const double burstCentre = (burstFrames - 1) / 2.0 / kSampleRate;
    Timing timing{0};
    for (int repeat = 1; repeat <= 4; ++repeat) {
        const double expected = burstCentre + repeat * repeatSeconds;
        const int from = static_cast<int>((expected - 0.5 * repeatSeconds) * kSampleRate);
        const int to = static_cast<int>((expected + 0.5 * repeatSeconds) * kSampleRate);
        const double centre = energyCentre(heard, from, to);
        timing.worstMs = std::max(timing.worstMs, std::abs(centre - expected) * 1000.0);
    }
    return timing;
}

template<class Effect>
class BeatFxRepeatTimingTest : public ::testing::Test {};

using InsertEchoes = ::testing::Types<BeatFxHpfEcho,
        BeatFxLpfEcho,
        BeatFxBpfEcho,
        BeatFxCrushEcho,
        BeatFxUpEcho,
        BeatFxDownEcho,
        BeatFxSpiralUp,
        BeatFxSpiralDown>;

class InsertEchoNames {
  public:
    template<class T>
    static std::string GetName(int) {
        return T::getId().section(QChar('.'), -1).toStdString();
    }
};

TYPED_TEST_SUITE(BeatFxRepeatTimingTest, InsertEchoes, InsertEchoNames);

// Repeats 1 to 4 come within 5 ms of n x the BEAT time, at 90, 128 and
// 174 BPM, for 1/4, 1/2 and 1 beat. The values for 1/16 and 1/8 are
// printed (lines that start with "TIMING") but not checked: there the
// repeats are 19 to 83 ms apart and the windows of the measurement overlap
// the smear of the pitch shifter.
TYPED_TEST(BeatFxRepeatTimingTest, RepeatsComeOnTheBeat) {
    const QString id = TypeParam::getId().section(QChar('.'), -1);
    for (const double bpm : {90.0, 128.0, 174.0, 200.0}) {
        for (int beatIndex = 0; beatIndex <= 4; ++beatIndex) {
            const Timing timing = repeatTiming<TypeParam>(bpm, beatIndex);
            std::printf("TIMING %s bpm=%.0f step=%d worst=%.2f ms\n",
                    id.toLatin1().constData(),
                    bpm,
                    beatIndex,
                    timing.worstMs);
            if (beatIndex >= 2 && bpm < 190) {
                EXPECT_LE(timing.worstMs, 5.0) << bpm << " BPM, step " << beatIndex;
            }
        }
    }
}

} // namespace
// End of AI-generated text.

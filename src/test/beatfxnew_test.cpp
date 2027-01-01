// AI-generated (Claude Code). Start of AI-generated text.
// Tests of the Mix Two BEAT FX that B2 adds: FILTER, HELIX, HPF ECHO, LPF
// ECHO, BPF ECHO and CRUSH ECHO. What the sound of each one does, not how it
// compares with rekordbox (no recording exists yet). The quality tests of
// beatfxquality_test.cpp run for them too.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "effects/backends/builtin/beatfxechoeffect.h"
#include "effects/backends/builtin/beatfxfilterechoeffect.h"
#include "effects/backends/builtin/beatfxfiltereffect.h"
#include "test/beatfxtestrig.h"

namespace {

using beatfxtest::Noise;
using beatfxtest::Rig;
using beatfxtest::Sine;

constexpr double kBeatSeconds = 0.5;
constexpr double kOne = 4; // index of 1 beat (9 and 11 steps)

double rms(const std::vector<float>& v, std::size_t from = 0, std::size_t to = 0) {
    if (to == 0 || to > v.size()) {
        to = v.size();
    }
    double sum = 0;
    for (std::size_t i = from; i < to; ++i) {
        sum += static_cast<double>(v[i]) * v[i];
    }
    return to > from ? std::sqrt(sum / (to - from)) : 0;
}

// Runs `Effect` at 1 beat and full LEVEL/DEPTH: a sine of `hz` for one beat,
// then silence for `silentSeconds`. Returns all heard samples.
template<class Effect>
std::vector<float> burstThenSilence(double hz, double silentSeconds, double depth = 1.0) {
    Rig<Effect> rig(kOne, depth);
    rig.setGrid(kBeatSeconds);
    Sine sine(hz, 0.5, rig.sampleRate());
    const int n = rig.bufferFrames();
    const int soundBuffers = static_cast<int>(kBeatSeconds * rig.sampleRate() / n);
    const int silentBuffers = static_cast<int>(silentSeconds * rig.sampleRate() / n);
    const std::vector<float> silence(rig.samplesPerBuffer(), 0.0f);
    std::vector<float> heard;
    for (int b = 0; b < soundBuffers + silentBuffers; ++b) {
        const auto in = b < soundBuffers ? sine.next(n) : silence;
        const auto& out = rig.run(in.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        heard.insert(heard.end(), out.begin(), out.end());
    }
    return heard;
}

// RMS of the repeats after the input stops.
template<class Effect>
double tailRms(double hz) {
    const auto heard = burstThenSilence<Effect>(hz, 1.0);
    const std::size_t start = static_cast<std::size_t>(kBeatSeconds * 48000) * 2 + 512;
    return rms(heard, start);
}

TEST(BeatFxNewEffectTest, FilterDepthZeroIsTheDrySound) {
    Rig<BeatFxFilterEffect> rig(kOne, 0.0);
    rig.setGrid(kBeatSeconds);
    Noise noise(0.5);
    double difference = 0;
    for (int b = 0; b < 100; ++b) {
        const auto in = noise.next(rig.bufferFrames());
        const auto& out = rig.run(in.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        if (b > 0) {
            for (int i = 0; i < rig.samplesPerBuffer(); ++i) {
                difference = std::max(difference, static_cast<double>(std::abs(out[i] - in[i])));
            }
        }
    }
    EXPECT_LE(difference, 1e-6);
}

TEST(BeatFxNewEffectTest, FilterCutsMoreAtMoreDepth) {
    const auto levelDb = [](double depth) {
        Rig<BeatFxFilterEffect> rig(kOne, depth);
        rig.setGrid(kBeatSeconds);
        Noise noise(0.5);
        std::vector<float> ins, outs;
        for (int b = 0; b < 400; ++b) {
            const auto in = noise.next(rig.bufferFrames());
            const auto& out = rig.run(in.data(),
                    b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
            ins.insert(ins.end(), in.begin(), in.end());
            outs.insert(outs.end(), out.begin(), out.end());
        }
        return 20 * std::log10(rms(outs) / rms(ins));
    };
    // The test noise has most of its energy below 2 kHz, so the sweep
    // (12 kHz down to 150 Hz and back) takes away about 2.7 dB on average
    // at full depth, and less at a smaller depth.
    const double full = levelDb(1.0);
    EXPECT_LT(full, -2.0);
    EXPECT_LT(full, levelDb(0.5) - 0.5);
}

TEST(BeatFxNewEffectTest, HelixFreezesAtFullDepth) {
    // One beat (24000 frames) of a sine, then silence: the frozen loop
    // keeps its level.
    const auto heard = burstThenSilence<BeatFxHelixEffect>(440, 4.5);
    const std::size_t loop = 24000 * 2;
    const double second = rms(heard, loop, 2 * loop);
    const double eighth = rms(heard, 7 * loop, 8 * loop);
    ASSERT_GT(second, 0.2);
    EXPECT_NEAR(0.0, 20 * std::log10(eighth / second), 0.1);
}

TEST(BeatFxNewEffectTest, HelixAtDepthZeroRepeatsOnce) {
    const auto heard = burstThenSilence<BeatFxHelixEffect>(440, 1.5, 0.0);
    const std::size_t loop = 24000 * 2;
    EXPECT_GT(rms(heard, loop, 2 * loop), 0.2);
    EXPECT_LT(rms(heard, 2 * loop + 1024, 3 * loop), 1e-3);
}

TEST(BeatFxNewEffectTest, HpfEchoRemovesTheLows) {
    EXPECT_LT(tailRms<BeatFxHpfEcho>(100), 0.25 * tailRms<BeatFxEcho>(100));
    EXPECT_GT(tailRms<BeatFxHpfEcho>(5000), 0.5 * tailRms<BeatFxEcho>(5000));
}

TEST(BeatFxNewEffectTest, LpfEchoRemovesTheHighs) {
    EXPECT_LT(tailRms<BeatFxLpfEcho>(8000), 0.25 * tailRms<BeatFxEcho>(8000));
    EXPECT_GT(tailRms<BeatFxLpfEcho>(200), 0.5 * tailRms<BeatFxEcho>(200));
}

TEST(BeatFxNewEffectTest, BpfEchoRemovesTheLowsAndTheHighs) {
    EXPECT_LT(tailRms<BeatFxBpfEcho>(80), 0.25 * tailRms<BeatFxEcho>(80));
    EXPECT_LT(tailRms<BeatFxBpfEcho>(10000), 0.25 * tailRms<BeatFxEcho>(10000));
    EXPECT_GT(tailRms<BeatFxBpfEcho>(1000), 0.25 * tailRms<BeatFxEcho>(1000));
}

TEST(BeatFxNewEffectTest, CrushEchoRepeatsAreHeldSamples) {
    const auto heard = burstThenSilence<BeatFxCrushEcho>(440, 1.0);
    const std::size_t start = static_cast<std::size_t>(kBeatSeconds * 48000) * 2 + 512;
    int equal = 0;
    int counted = 0;
    for (std::size_t i = start + 2; i < heard.size(); i += 2) {
        if (std::abs(heard[i]) < 1e-4f) {
            continue;
        }
        ++counted;
        equal += heard[i] == heard[i - 2] ? 1 : 0;
    }
    ASSERT_GT(counted, 1000);
    // A hold of 48000 / 11025 = 4.35 frames: about 3 of 4 frames repeat the
    // one before.
    EXPECT_GT(static_cast<double>(equal) / counted, 0.6);
}

} // namespace
// End of AI-generated text.

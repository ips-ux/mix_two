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
#include "effects/backends/builtin/beatfxnoiseeffect.h"
#ifndef __MACAPPSTORE__
#include "effects/backends/builtin/beatfxreverbeffect.h"
#include "effects/backends/builtin/beatfxshimmerreverbeffect.h"
#endif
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

// ---- The pitch family (S7) ----

// The frequency of the left channel from its zero crossings in [from, to).
double frequencyOf(const std::vector<float>& heard, int from, int to) {
    int crossings = 0;
    for (int f = from + 1; f < to; ++f) {
        if ((heard[f * 2] >= 0) != (heard[(f - 1) * 2] >= 0)) {
            ++crossings;
        }
    }
    return crossings / 2.0 / ((to - from) / 48000.0);
}

// The first repeat (the second beat) against the 440 Hz input. The window
// leaves out 50 ms at each end. The bound is 25 cents: the two voices of
// the shifter blend, which moves single zero crossings a little.
template<class Effect>
void expectFirstRepeatShiftedBy(double semitones) {
    const auto heard = burstThenSilence<Effect>(440, 1.0);
    const double measured = frequencyOf(heard, 24000 + 2400, 48000 - 2400);
    const double expected = 440 * std::exp2(semitones / 12.0);
    EXPECT_NEAR(0.0, 1200 * std::log2(measured / expected), 25.0)
            << measured << " Hz, expected " << expected << " Hz";
}

TEST(BeatFxNewEffectTest, UpEchoRepeatRisesTwoSemitones) {
    expectFirstRepeatShiftedBy<BeatFxUpEcho>(2.0);
}

TEST(BeatFxNewEffectTest, DownEchoRepeatFallsTwoSemitones) {
    expectFirstRepeatShiftedBy<BeatFxDownEcho>(-2.0);
}

TEST(BeatFxNewEffectTest, SpiralUpRepeatRisesOneSemitone) {
    expectFirstRepeatShiftedBy<BeatFxSpiralUp>(1.0);
}

TEST(BeatFxNewEffectTest, SpiralDownRepeatFallsOneSemitone) {
    expectFirstRepeatShiftedBy<BeatFxSpiralDown>(-1.0);
}

#ifndef __MACAPPSTORE__
// Energy of the left channel at `hz` (Goertzel) in [from, end).
double energyAt(const std::vector<float>& heard, double hz, int from) {
    const int frames = static_cast<int>(heard.size() / 2);
    const double w = 2 * M_PI * hz / 48000.0;
    const double c = 2 * std::cos(w);
    double s1 = 0, s2 = 0;
    for (int f = from; f < frames; ++f) {
        const double s = heard[f * 2] + c * s1 - s2;
        s2 = s1;
        s1 = s;
    }
    return s1 * s1 + s2 * s2 - c * s1 * s2;
}

// After a 440 Hz burst, REVERB UP rings with 880 Hz (REVERB DOWN with
// 220 Hz) much more than REVERB does.
template<class Effect>
double octaveShare(double octaveHz) {
    const auto heard = burstThenSilence<Effect>(440, 1.0);
    return energyAt(heard, octaveHz, 24000) / energyAt(heard, 440, 24000);
}

TEST(BeatFxNewEffectTest, ReverbUpAddsTheOctaveAbove) {
    EXPECT_GT(octaveShare<BeatFxReverbUp>(880), 10 * octaveShare<BeatFxReverbEffect>(880));
}

TEST(BeatFxNewEffectTest, ReverbDownAddsTheOctaveBelow) {
    EXPECT_GT(octaveShare<BeatFxReverbDown>(220), 10 * octaveShare<BeatFxReverbEffect>(220));
}
#endif

// ---- NOISE ----

// With no input the heard sound is the noise alone, at 48 kHz, 1 beat of
// 0.5 s with a grid. Returns `seconds` of it after 0.25 s.
std::vector<float> noiseAlone(double depth, double seconds) {
    Rig<BeatFxNoiseEffect> rig(kOne, depth);
    rig.setGrid(kBeatSeconds);
    const std::vector<float> silence(rig.samplesPerBuffer(), 0.0f);
    const int n = rig.bufferFrames();
    const int warm = static_cast<int>(0.25 * 48000 / n);
    const int buffers = warm + static_cast<int>(seconds * 48000 / n);
    std::vector<float> heard;
    for (int b = 0; b < buffers; ++b) {
        const auto& out = rig.run(silence.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        if (b >= warm) {
            heard.insert(heard.end(), out.begin(), out.end());
        }
    }
    return heard;
}

TEST(BeatFxNewEffectTest, NoiseLevelFollowsDepth) {
    const double full = rms(noiseAlone(1.0, 2.0));
    const double half = rms(noiseAlone(0.5, 2.0));
    ASSERT_GT(full, 0.01);
    EXPECT_NEAR(0.5, half / full, 0.05);
}

TEST(BeatFxNewEffectTest, NoiseRisesAcrossEachBeat) {
    // The rig's grid starts on a beat at frame 0, so frame f is at beat
    // phase (f mod 24000) / 24000. Compare the share of high frequencies
    // (the energy of the sample-to-sample difference against the energy)
    // late in the beat with early in the beat.
    Rig<BeatFxNoiseEffect> rig(kOne, 1.0);
    rig.setGrid(kBeatSeconds);
    const std::vector<float> silence(rig.samplesPerBuffer(), 0.0f);
    double earlyDiff = 0, earlyEnergy = 0, lateDiff = 0, lateEnergy = 0;
    float previous = 0;
    int frame = 0;
    for (int b = 0; b < 4 * 48000 / rig.bufferFrames(); ++b) {
        const auto& out = rig.run(silence.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        for (int f = 0; f < rig.bufferFrames(); ++f, ++frame) {
            const float v = out[f * 2];
            const double phase = (frame % 24000) / 24000.0;
            const double d = v - previous;
            previous = v;
            if (frame < 24000) {
                continue;
            }
            if (phase > 0.05 && phase < 0.25) {
                earlyDiff += d * d;
                earlyEnergy += static_cast<double>(v) * v;
            } else if (phase > 0.75 && phase < 0.95) {
                lateDiff += d * d;
                lateEnergy += static_cast<double>(v) * v;
            }
        }
    }
    EXPECT_GT(lateDiff / lateEnergy, 1.5 * (earlyDiff / earlyEnergy));
}

} // namespace
// End of AI-generated text.

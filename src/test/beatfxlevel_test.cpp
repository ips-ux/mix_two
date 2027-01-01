// AI-generated (Claude Code). Start of AI-generated text.
// Level and clipping tests of the Mix Two BEAT FX: FLANGER, PHASER and
// ENIGMA JET at full LEVEL/DEPTH are as loud as the original sound (pink-like
// noise, within 1 dB), MOBIUS does not clip a loud input, the MOBIUS SAW
// wave has no full-size jump (its reset is band-limited), and the shared
// soft limit is unity below 1 and smooth above it.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "effects/backends/builtin/beatfxdsp.h"
#include "effects/backends/builtin/beatfxenigmajeteffect.h"
#include "effects/backends/builtin/beatfxflangereffect.h"
#include "effects/backends/builtin/beatfxmobiuseffect.h"
#include "test/beatfxtestrig.h"

namespace {

using beatfxtest::maxStep;
using beatfxtest::Noise;
using beatfxtest::Rig;
using beatfxtest::Sine;

constexpr double kBeatSeconds = 0.5;
// Index of 1 beat in the 11-step list and of +1 beat in the signed list.
constexpr double kWideOneBeat = 4;
constexpr double kSignedOneBeat = 15;
constexpr double kSigned64Beats = 21;

// RMS of the heard output against the input, in dB, after 0.5 s.
template<class Effect>
double fullDepthLevelDb(double beatIndex) {
    Rig<Effect> rig(beatIndex, 1.0);
    rig.setGrid(kBeatSeconds);
    Noise noise(0.5);
    const int n = rig.bufferFrames();
    const int buffers = 4 * rig.sampleRate() / n;
    const int warm = rig.sampleRate() / 2 / n;
    double in2 = 0, out2 = 0;
    for (int b = 0; b < buffers; ++b) {
        const auto in = noise.next(n);
        const auto& out = rig.run(in.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        if (b < warm) {
            continue;
        }
        for (int i = 0; i < n * 2; ++i) {
            in2 += static_cast<double>(in[i]) * in[i];
            out2 += static_cast<double>(out[i]) * out[i];
        }
    }
    return 10 * std::log10(out2 / in2);
}

TEST(BeatFxLevelTest, FlangerFullDepthIsAsLoudAsTheDrySound) {
    EXPECT_NEAR(0.0, fullDepthLevelDb<BeatFxFlanger>(kWideOneBeat), 1.0);
}

TEST(BeatFxLevelTest, PhaserFullDepthIsAsLoudAsTheDrySound) {
    EXPECT_NEAR(0.0, fullDepthLevelDb<BeatFxPhaser>(kWideOneBeat), 1.0);
}

TEST(BeatFxLevelTest, EnigmaJetFullDepthIsAsLoudAsTheDrySound) {
    EXPECT_NEAR(0.0, fullDepthLevelDb<BeatFxEnigmaJetEffect>(kSignedOneBeat), 1.0);
}

// At LEVEL/DEPTH 0 the MOBIUS wave is silent: a loud input (peak 1.4, above
// full scale, which the engine allows) passes unchanged, not clipped at 1.
template<class Effect>
void expectLoudInputPassesUnclipped() {
    Rig<Effect> rig(kSignedOneBeat, 0.0);
    rig.setGrid(kBeatSeconds);
    Sine sine(440, 1.4, rig.sampleRate());
    double difference = 0;
    double peak = 0;
    for (int b = 0; b < 40; ++b) {
        const auto in = sine.next(rig.bufferFrames());
        const auto& out = rig.run(in.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        for (int i = 0; i < rig.samplesPerBuffer(); ++i) {
            difference = std::max(difference, static_cast<double>(std::abs(out[i] - in[i])));
            peak = std::max(peak, static_cast<double>(std::abs(out[i])));
        }
    }
    EXPECT_LE(difference, 1e-6);
    EXPECT_GT(peak, 1.3);
}

TEST(BeatFxLevelTest, MobiusSawPassesALoudInputUnclipped) {
    expectLoudInputPassesUnclipped<BeatFxMobiusSaw>();
}

TEST(BeatFxLevelTest, MobiusTriPassesALoudInputUnclipped) {
    expectLoudInputPassesUnclipped<BeatFxMobiusTri>();
}

// With no input the MOBIUS SAW wave alone sounds. A naive sawtooth jumps by
// twice its amplitude at each reset; the voices are octaves apart, so
// several reset at the same sample (the naive wave jumped by 1.48 here). The
// band-limited reset spreads each jump over two samples. When the reset
// falls between two samples, one of the two steps still holds up to about
// three quarters of the jump, so the bound is 1.2 (below the naive 1.48).
TEST(BeatFxLevelTest, MobiusSawResetIsSpreadOverTwoSamples) {
    Rig<BeatFxMobiusSaw> rig(kSigned64Beats, 1.0);
    rig.setGrid(kBeatSeconds);
    const std::vector<float> silence(rig.samplesPerBuffer(), 0.0f);
    std::vector<float> previous = {0, 0};
    double step = 0;
    for (int b = 0; b < 100; ++b) {
        const auto& out = rig.run(silence.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        if (b > 0) {
            step = std::max(step, maxStep(out, previous.data()));
        }
        previous = {out[out.size() - 2], out[out.size() - 1]};
    }
    EXPECT_LE(step, 1.2);
}

TEST(BeatFxDspTest, SoftLimitIsUnityBelowOneAndSmoothAbove) {
    for (const float x : {-1.0f, -0.5f, 0.0f, 0.3f, 1.0f}) {
        EXPECT_FLOAT_EQ(x, beatfx::softLimit(x));
    }
    // The slope just above 1 is 1 (no corner), and it falls after that.
    const float h = 1e-3f;
    EXPECT_NEAR(1.0, (beatfx::softLimit(1.0f + h) - beatfx::softLimit(1.0f)) / h, 0.01);
    EXPECT_LT(beatfx::softLimit(3.0f) - beatfx::softLimit(2.0f), 1.0f);
    // It does not pass 2 (in float it reaches 2 only far above) and keeps the
    // sign.
    EXPECT_LT(beatfx::softLimit(3.0f), 2.0f);
    EXPECT_LE(beatfx::softLimit(100.0f), 2.0f);
    EXPECT_GT(beatfx::softLimit(100.0f), 1.9f);
    EXPECT_FLOAT_EQ(-beatfx::softLimit(1.7f), beatfx::softLimit(-1.7f));
}

TEST(BeatFxDspTest, PolyBlepIsZeroAwayFromTheReset) {
    const double dt = 0.01;
    EXPECT_DOUBLE_EQ(0.0, beatfx::polyBlep(0.5, dt));
    EXPECT_DOUBLE_EQ(-1.0, beatfx::polyBlep(0.0, dt));
    EXPECT_NEAR(1.0, beatfx::polyBlep(1.0 - 1e-12, dt), 1e-6);
}

} // namespace
// End of AI-generated text.

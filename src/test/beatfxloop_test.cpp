// AI-generated (Claude Code). Start of AI-generated text.
// Tests of the Mix Two BEAT FX REV ROLL, REV DELAY and STRETCH: what each
// one does, not how it compares with rekordbox (no recording exists yet).
// The quality tests of beatfxquality_test.cpp run for them too.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "effects/backends/builtin/beatfxreverseeffect.h"
#include "effects/backends/builtin/beatfxstretcheffect.h"
#include "test/beatfxtestrig.h"

namespace {

using beatfxtest::Rig;

constexpr int kRate = 48000;
constexpr double kBeatSeconds = 0.5;
constexpr double kHalf = 3;
constexpr double kOne = 4;

double rmsLeft(const std::vector<float>& heard, int from, int to) {
    double sum = 0;
    for (int f = from; f < to; ++f) {
        sum += static_cast<double>(heard[f * 2]) * heard[f * 2];
    }
    return std::sqrt(sum / std::max(1, to - from));
}

// Runs `Effect` at full LEVEL/DEPTH for `frames` frames; input frame f is
// `signal(f)` on both channels. Returns all heard samples.
template<class Effect, class Signal>
std::vector<float> runSignal(double beatIndex, int frames, Signal signal) {
    Rig<Effect> rig(beatIndex, 1.0, kRate);
    rig.setGrid(kBeatSeconds);
    const int n = rig.bufferFrames();
    std::vector<float> in(rig.samplesPerBuffer());
    std::vector<float> heard;
    for (int start = 0; start < frames; start += n) {
        for (int f = 0; f < n; ++f) {
            const auto v = static_cast<float>(signal(start + f));
            in[f * 2] = v;
            in[f * 2 + 1] = v;
        }
        const auto& out = rig.run(in.data(),
                start == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        heard.insert(heard.end(), out.begin(), out.end());
    }
    return heard;
}

// A 440 Hz sine whose level rises from 0.1 to 0.6 over `rampFrames`, then
// stays at 0.6 (or stops, if `stop`).
auto risingSine(int rampFrames, bool stop) {
    return [rampFrames, stop](int f) {
        if (stop && f >= rampFrames) {
            return 0.0;
        }
        const double level = 0.1 + 0.5 * std::min(1.0, static_cast<double>(f) / rampFrames);
        return level * std::sin(2 * M_PI * 440.0 * f / kRate);
    };
}

TEST(BeatFxLoopEffectTest, RevRollPlaysTheRecordingBackward) {
    // 1/2 beat = 12000 frames. The second pass is the recording backward:
    // loud first, quiet at its end.
    const int loop = static_cast<int>(0.5 * kBeatSeconds * kRate);
    const auto heard = runSignal<BeatFxRevRollEffect>(kHalf, 3 * loop, risingSine(loop, true));
    const double start = rmsLeft(heard, loop + 256, loop + loop / 4);
    const double end = rmsLeft(heard, 2 * loop - loop / 4, 2 * loop - 256);
    EXPECT_GT(start, 2.5 * end) << start << " " << end;
}

TEST(BeatFxLoopEffectTest, RevDelayRepeatsPlayBackward) {
    // A 30 ms burst that rises slowly and stops fast (1 ms). A backward
    // repeat starts fast and fades slowly: its largest rise from one 2.5 ms
    // block to the next is larger than its largest fall.
    const int burst = static_cast<int>(0.030 * kRate);
    const int fade = kRate / 1000;
    auto signal = [burst, fade](int f) {
        if (f >= burst) {
            return 0.0;
        }
        double level = 0.5 * f / burst;
        if (f > burst - fade) {
            level *= static_cast<double>(burst - f) / fade;
        }
        return level * std::sin(2 * M_PI * 1000.0 * f / kRate);
    };
    const auto heard = runSignal<BeatFxRevDelayEffect>(kHalf, kRate * 2, signal);
    const int block = kRate / 400;
    std::vector<double> levels;
    for (int f = burst + block; f + block <= static_cast<int>(heard.size() / 2); f += block) {
        levels.push_back(rmsLeft(heard, f, f + block));
    }
    double rise = 0;
    double fall = 0;
    double peak = 0;
    for (std::size_t i = 1; i < levels.size(); ++i) {
        rise = std::max(rise, levels[i] - levels[i - 1]);
        fall = std::max(fall, levels[i - 1] - levels[i]);
        peak = std::max(peak, levels[i]);
    }
    ASSERT_GT(peak, 0.05);
    EXPECT_GT(rise, 2.0 * fall) << rise << " " << fall;
}

TEST(BeatFxLoopEffectTest, StretchLoopsTheBeatAtHalfSpeedWithThePitchKept) {
    // 1 beat = 24000 frames. At half speed, 1.1 to 1.3 beats after ON the
    // loop plays 0.55 to 0.65 of the recording (level about 0.4); at normal
    // speed it would play 0.1 to 0.3 again (level about 0.2).
    const int loop = static_cast<int>(kBeatSeconds * kRate);
    const auto heard = runSignal<BeatFxStretchEffect>(kOne, 3 * loop, risingSine(loop, false));
    const int from = loop + loop / 10;
    const int to = loop + 3 * loop / 10;
    const double late = rmsLeft(heard, from, to);
    const double early = rmsLeft(heard, loop / 10, 3 * loop / 10);
    EXPECT_GT(late, 1.8 * early) << late << " " << early;
    // The pitch stays 440 Hz (half speed without the grains would be
    // 220 Hz).
    int crossings = 0;
    for (int f = from + 1; f < to; ++f) {
        if ((heard[f * 2] >= 0) != (heard[(f - 1) * 2] >= 0)) {
            ++crossings;
        }
    }
    const double hz = crossings / 2.0 / (static_cast<double>(to - from) / kRate);
    EXPECT_NEAR(440.0, hz, 44.0);
}

} // namespace
// End of AI-generated text.

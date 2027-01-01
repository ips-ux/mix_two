// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the main and booth peak limiter.
#include "engine/enginelimiter.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

const mixxx::audio::SampleRate kRate(44100);
constexpr std::size_t kSamples = 2048; // 1024 stereo frames

std::vector<CSAMPLE> sine(double amplitude, std::size_t offset = 0) {
    std::vector<CSAMPLE> buffer(kSamples);
    for (std::size_t i = 0; i < kSamples / 2; ++i) {
        const auto value = static_cast<CSAMPLE>(
                amplitude * std::sin(2 * M_PI * 440.0 * (offset + i) / kRate.value()));
        buffer[i * 2] = value;
        buffer[i * 2 + 1] = value;
    }
    return buffer;
}

CSAMPLE peakOf(const std::vector<CSAMPLE>& buffer) {
    CSAMPLE peak = 0;
    for (const CSAMPLE value : buffer) {
        peak = std::max(peak, std::fabs(value));
    }
    return peak;
}

TEST(EngineLimiterTest, QuietSignalPassesBitExact) {
    EngineLimiter limiter;
    auto buffer = sine(0.9);
    const auto original = buffer;
    limiter.process(buffer.data(), buffer.size(), kRate);
    EXPECT_EQ(original, buffer);
    EXPECT_EQ(1.0f, limiter.gain());
}

TEST(EngineLimiterTest, LoudSineNeverExceedsTheCeiling) {
    EngineLimiter limiter;
    for (int i = 0; i < 20; ++i) {
        auto buffer = sine(2.0, i * kSamples / 2);
        limiter.process(buffer.data(), buffer.size(), kRate);
        EXPECT_LE(peakOf(buffer), EngineLimiter::kCeiling * 1.000001f);
        // The limiter works: the loud sine stays near the ceiling.
        EXPECT_GT(peakOf(buffer), EngineLimiter::kCeiling * 0.9f);
    }
}

TEST(EngineLimiterTest, StereoLinkedGain) {
    EngineLimiter limiter;
    std::vector<CSAMPLE> buffer(kSamples, 0.0f);
    for (std::size_t i = 0; i < kSamples; i += 2) {
        buffer[i] = 2.0f;
        buffer[i + 1] = 0.5f;
    }
    limiter.process(buffer.data(), buffer.size(), kRate);
    for (std::size_t i = 0; i < kSamples; i += 2) {
        EXPECT_FLOAT_EQ(buffer[i] / 4.0f, buffer[i + 1]);
    }
}

TEST(EngineLimiterTest, ReleasesToUnityWithinOneSecond) {
    EngineLimiter limiter;
    auto loud = sine(2.0);
    limiter.process(loud.data(), loud.size(), kRate);
    EXPECT_LT(limiter.gain(), 0.6f);
    std::size_t frames = 0;
    while (frames < static_cast<std::size_t>(kRate.value())) {
        auto quiet = sine(0.1, frames);
        limiter.process(quiet.data(), quiet.size(), kRate);
        frames += kSamples / 2;
    }
    EXPECT_EQ(1.0f, limiter.gain());
    // And bit-exact again.
    auto buffer = sine(0.5);
    const auto original = buffer;
    limiter.process(buffer.data(), buffer.size(), kRate);
    EXPECT_EQ(original, buffer);
}

} // namespace
// End of AI-generated text.

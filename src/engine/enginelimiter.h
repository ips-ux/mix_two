#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: a peak limiter for the main and booth outputs, as rekordbox has.
// Stereo-linked, instant attack, no look-ahead (no added latency), release
// 100 ms. A signal below the ceiling passes bit-exact.

#include <cstddef>

#include "audio/types.h"
#include "util/types.h"

class EngineLimiter {
  public:
    /// -0.3 dBFS.
    static constexpr CSAMPLE kCeiling = 0.9660509f;
    static constexpr double kReleaseSeconds = 0.1;

    EngineLimiter() = default;

    /// pInOut is interleaved stereo; bufferSize counts samples (2 per frame).
    void process(CSAMPLE* pInOut, std::size_t bufferSize, mixxx::audio::SampleRate sampleRate);

    CSAMPLE_GAIN gain() const {
        return 1.0f - m_reduction;
    }

  private:
    CSAMPLE_GAIN m_reduction = 0.0f;
    CSAMPLE_GAIN m_releaseKeep = 0.0f;
    mixxx::audio::SampleRate m_sampleRate;
};
// End of AI-generated text.

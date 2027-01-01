// AI-generated (Claude Code). Start of AI-generated text.
#include "engine/enginelimiter.h"

#include <algorithm>
#include <cmath>

namespace {

// Below this distance from 1 (-0.0009 dB) the gain snaps back to exactly 1,
// so that the signal passes bit-exact again (after about 0.85 s).
constexpr CSAMPLE_GAIN kUnitySnap = 1e-4f;

} // namespace

void EngineLimiter::process(CSAMPLE* pInOut,
        std::size_t bufferSize,
        mixxx::audio::SampleRate sampleRate) {
    if (sampleRate != m_sampleRate && sampleRate.isValid()) {
        m_sampleRate = sampleRate;
        // One-pole release: the distance to 1 falls to 1/e in kReleaseSeconds.
        m_releaseKeep = static_cast<CSAMPLE_GAIN>(
                std::exp(-1.0 / (kReleaseSeconds * sampleRate.value())));
    }
    // The state is the gain reduction (1 - gain): near a gain of 1 a float
    // gain is too coarse for the small release steps, the reduction is not.
    CSAMPLE_GAIN reduction = m_reduction;
    for (std::size_t i = 0; i + 1 < bufferSize; i += 2) {
        const CSAMPLE peak = std::max(std::fabs(pInOut[i]), std::fabs(pInOut[i + 1]));
        if (peak * (1.0f - reduction) > kCeiling) {
            reduction = 1.0f - kCeiling / peak;
        }
        if (reduction != 0.0f) {
            const CSAMPLE_GAIN gain = 1.0f - reduction;
            pInOut[i] *= gain;
            pInOut[i + 1] *= gain;
            reduction *= m_releaseKeep;
            if (reduction < kUnitySnap) {
                reduction = 0.0f;
            }
        }
    }
    m_reduction = reduction;
}
// End of AI-generated text.

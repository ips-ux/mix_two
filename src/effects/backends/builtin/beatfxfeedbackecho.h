#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the echo core that several BEAT FX share. A stereo delay line
// whose read point crossfades to a new BEAT time (TapCrossfader), with an
// "insert" in the feedback path (a filter, a crusher, a pitch shifter), so
// each repeat passes the insert once more. The feedback goes through the
// soft limit. Everything is allocation-free after resize().
//
// An insert is a class with resize(engineParameters) (outside the audio
// thread), clear(), prepare(sampleRate, delayFrames) (once per buffer),
// latencyFrames(sampleRate) (its delay, once per frame) and
// process(&left, &right, sampleRate) (once per frame). The tap is read the
// latency earlier, so each repeat comes at the BEAT time.

#include <algorithm>

#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/backends/builtin/beatfxdsp.h"

namespace beatfx {

/// An insert that does nothing: a plain echo.
struct NoInsert {
    void resize(const mixxx::EngineParameters&) {
    }
    void clear() {
    }
    void prepare(double, double) {
    }
    double latencyFrames(double) const {
        return 0;
    }
    void process(CSAMPLE*, CSAMPLE*, double) {
    }
};

template<class Insert>
class FeedbackEcho {
  public:
    // 16 beats at 120 BPM, as ECHO.
    static constexpr double kMaxSeconds = 8.0;

    void resize(const mixxx::EngineParameters& engineParameters) {
        line.resize(engineParameters, kMaxSeconds);
        insert.resize(engineParameters);
        clear();
    }
    void clear() {
        line.clear();
        tap.clear();
        insert.clear();
    }
    /// Call once per buffer with the wanted delay in frames.
    void beginBuffer(double targetFrames, int frames, double sampleRate) {
        const double maxFrames = line.frames() - 2;
        const double delayFrames = std::min(targetFrames, maxFrames);
        insert.prepare(sampleRate, delayFrames);
        tap.beginBuffer(delayFrames, frames, sampleRate);
    }
    /// One frame: returns the echo (after the insert) and writes the input
    /// plus the echo times `feedback` into the line.
    void process(CSAMPLE inLeft,
            CSAMPLE inRight,
            CSAMPLE feedback,
            double sampleRate,
            CSAMPLE* pLeft,
            CSAMPLE* pRight) {
        CSAMPLE left, right;
        tap.read(line, &left, &right, insert.latencyFrames(sampleRate));
        insert.process(&left, &right, sampleRate);
        line.write(softLimit(inLeft + left * feedback), softLimit(inRight + right * feedback));
        *pLeft = left;
        *pRight = right;
    }

    DelayLine line;
    TapCrossfader tap;
    Insert insert;
};

} // namespace beatfx
// End of AI-generated text.

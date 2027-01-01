// AI-generated (Claude Code). Start of AI-generated text.
// Tests of the Mix Two BEAT FX SLIP ROLL and PITCH behaviour: SLIP ROLL
// records again only on a new BEAT value, not when the tempo moves a
// little (sync nudges, the tempo fader); PITCH has no silent gap when it
// comes on, and at LEVEL/DEPTH 0 it is the original sound.
#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "effects/backends/builtin/beatfxreverseeffect.h"
#include "effects/backends/builtin/beatfxrolleffect.h"
#ifdef __RUBBERBAND__
#include "effects/backends/builtin/beatfxpitcheffect.h"
#endif
#include "test/beatfxtestrig.h"

namespace {

using beatfxtest::Rig;
using beatfxtest::Sine;

constexpr double kBeatSeconds = 0.5;
constexpr double kQuarter = 2;
constexpr double kHalf = 3;

double rms(const std::vector<float>& v) {
    double sum = 0;
    for (float s : v) {
        sum += static_cast<double>(s) * s;
    }
    return std::sqrt(sum / std::max<std::size_t>(1, v.size()));
}

// SLIP ROLL at 1/2 beat records a sine, then the input goes silent. The
// tempo moves by +-0.1 % at every buffer. Returns the RMS of the last 0.25 s.
double slipRollTailRms(bool stepTheBeat) {
    Rig<BeatFxSlipRoll> rig(kHalf, 1.0);
    rig.setBeatLength(kBeatSeconds);
    Sine sine(440, 0.5, rig.sampleRate());
    const int n = rig.bufferFrames();
    const std::vector<float> silence(rig.samplesPerBuffer(), 0.0f);
    const int soundBuffers = static_cast<int>(0.3 * rig.sampleRate() / n);
    const int silentBuffers = rig.sampleRate() / n;
    const int tailBuffers = static_cast<int>(0.25 * rig.sampleRate() / n);
    std::vector<float> tail;
    for (int b = 0; b < soundBuffers + silentBuffers; ++b) {
        rig.setBeatLength(kBeatSeconds * (b % 2 == 0 ? 1.001 : 0.999));
        if (stepTheBeat && b == soundBuffers + 10) {
            rig.setBeat(kQuarter);
        }
        const auto in = b < soundBuffers ? sine.next(n) : silence;
        const auto& out = rig.run(in.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        if (b >= soundBuffers + silentBuffers - tailBuffers) {
            tail.insert(tail.end(), out.begin(), out.end());
        }
    }
    return rms(tail);
}

TEST(BeatFxRollTest, SlipRollKeepsItsLoopWhenTheTempoMovesSlightly) {
    EXPECT_GT(slipRollTailRms(false), 0.1);
}

TEST(BeatFxRollTest, SlipRollRecordsAgainOnABeatStep) {
    // The new recording is of the silence.
    EXPECT_LT(slipRollTailRms(true), 1e-3);
}

// ROLL or SLIP ROLL at 1/2 beat on a 440 Hz sine for 4 s. With `jitter` the
// tempo moves by +-0.5 % at every buffer. Returns the largest step of the
// output after the first buffer.
template<class Effect>
double rollLargestStep(bool jitter) {
    Rig<Effect> rig(kHalf, 1.0);
    rig.setBeatLength(kBeatSeconds);
    Sine sine(440, 0.5, rig.sampleRate());
    const int n = rig.bufferFrames();
    const int buffers = 4 * rig.sampleRate() / n;
    std::vector<float> previous = {0, 0};
    double step = 0;
    for (int b = 0; b < buffers; ++b) {
        if (jitter) {
            rig.setBeatLength(kBeatSeconds * (b % 2 == 0 ? 1.005 : 0.995));
        }
        const auto in = sine.next(n);
        const auto& out = rig.run(in.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        if (b > 0) {
            step = std::max(step, beatfxtest::maxStep(out, previous.data()));
        }
        previous = {out[out.size() - 2], out[out.size() - 1]};
    }
    return step;
}

// A tempo change with the same BEAT step takes effect when the loop starts
// again, so it does not move the seam crossfade in the middle of a pass.
template<class Effect>
void expectNoStepWhenTheTempoMoves() {
    const double sineStep = 0.5 * 2 * M_PI * 440 / 48000;
    const double steady = rollLargestStep<Effect>(false);
    EXPECT_LE(rollLargestStep<Effect>(true), 1.5 * std::max(steady, sineStep));
}

TEST(BeatFxRollTest, RollHasNoStepWhenTheTempoMoves) {
    expectNoStepWhenTheTempoMoves<BeatFxRoll>();
}

TEST(BeatFxRollTest, SlipRollHasNoStepWhenTheTempoMoves) {
    expectNoStepWhenTheTempoMoves<BeatFxSlipRoll>();
}

// The frame of the first sound after frame `after`: an impulse at frame 0,
// then silence, through `Effect` at 1/2 beat (12000 frames) and full depth.
template<class Effect>
int firstSoundAfter(int after) {
    Rig<Effect> rig(kHalf, 1.0);
    rig.setBeatLength(kBeatSeconds);
    const int n = rig.bufferFrames();
    std::vector<float> in(rig.samplesPerBuffer(), 0.0f);
    for (int start = 0; start < 3 * 12000; start += n) {
        in[0] = in[1] = start == 0 ? 1.0f : 0.0f;
        const auto& out = rig.run(in.data(),
                start == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        for (int f = 0; f < n; ++f) {
            if (start + f > after && std::abs(out[f * 2]) > 1e-9f) {
                return start + f;
            }
        }
    }
    return -1;
}

// The first repeat starts exactly one loop after ON: ROLL plays frame 0
// again at frame 12000, not at frame 11999.
TEST(BeatFxRollTest, RollFirstRepeatIsExactlyOneLoopLate) {
    EXPECT_EQ(12000, firstSoundAfter<BeatFxRoll>(0));
    EXPECT_EQ(12000, firstSoundAfter<BeatFxSlipRoll>(0));
}

// REV ROLL plays the loop backward from frame 12000, so frame 0 comes
// again at the end of that pass, at frame 23999.
TEST(BeatFxRollTest, RevRollFirstPassIsExactlyOneLoopLate) {
    EXPECT_EQ(2 * 12000 - 1, firstSoundAfter<BeatFxRevRollEffect>(0));
}

#ifdef __RUBBERBAND__
TEST(BeatFxPitchTest, PitchHasNoSilentGapAtOn) {
    Rig<BeatFxPitchEffect> rig(kQuarter, 1.0);
    Sine sine(440, 0.5, rig.sampleRate());
    const int n = rig.bufferFrames();
    const int buffers = static_cast<int>(0.2 * rig.sampleRate() / n);
    int run = 0;
    int longest = 0;
    for (int b = 0; b < buffers; ++b) {
        const auto in = sine.next(n);
        const auto& out = rig.run(in.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        for (int f = 0; f < n; ++f) {
            run = std::abs(out[f * 2]) < 1e-4f ? run + 1 : 0;
            longest = std::max(longest, run);
        }
    }
    // A 440 Hz sine is below 1e-4 for less than one sample at each zero
    // crossing; 32 samples of silence is a gap.
    EXPECT_LE(longest, 32);
}

TEST(BeatFxPitchTest, PitchAtDepthZeroIsTheDrySound) {
    Rig<BeatFxPitchEffect> rig(kQuarter, 0.0);
    Sine sine(440, 0.5, rig.sampleRate());
    const int n = rig.bufferFrames();
    const int buffers = static_cast<int>(0.5 * rig.sampleRate() / n);
    double difference = 0;
    for (int b = 0; b < buffers; ++b) {
        const auto in = sine.next(n);
        const auto& out = rig.run(in.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        if (b >= buffers - 4) {
            for (int i = 0; i < n * 2; ++i) {
                difference = std::max(difference, static_cast<double>(std::abs(out[i] - in[i])));
            }
        }
    }
    EXPECT_LE(difference, 1e-4);
}

// PITCH on over a sine, OFF, then ON again over silence: the sound from
// before OFF that Rubber Band still holds is not heard, at 44.1, 48 and
// 96 kHz with 64 and 1024 frames per buffer. Then a new sine comes through
// shifted, so PITCH works again after the old sound is gone.
void expectNoOldSoundAtTheNextOn(int sampleRate, int bufferFrames) {
    Rig<BeatFxPitchEffect> rig(kQuarter, 1.0, sampleRate, bufferFrames);
    Sine sine(440, 0.5, rig.sampleRate());
    const int n = rig.bufferFrames();
    const int second = rig.sampleRate() / n;
    for (int b = 0; b < second; ++b) {
        const auto in = sine.next(n);
        rig.run(in.data(), b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
    }
    const auto last = sine.next(n);
    rig.run(last.data(), EffectEnableState::Disabling);
    const std::vector<float> silence(rig.samplesPerBuffer(), 0.0f);
    double oldPeak = 0;
    int lastOld = -1;
    for (int b = 0; b < second; ++b) {
        const auto& out = rig.run(silence.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        for (int i = 0; i < n * 2; ++i) {
            oldPeak = std::max(oldPeak, static_cast<double>(std::abs(out[i])));
            if (std::abs(out[i]) > 1e-6f) {
                lastOld = b * n + i / 2;
            }
        }
    }
    EXPECT_LE(oldPeak, 1e-6) << sampleRate << " Hz, " << bufferFrames
                             << " frames: old sound until frame " << lastOld;
    // A new sine: after 0.5 s the output differs from the input (shifted).
    double difference = 0;
    for (int b = 0; b < second; ++b) {
        const auto in = sine.next(n);
        const auto& out = rig.run(in.data());
        if (b >= second / 2) {
            for (int i = 0; i < n * 2; ++i) {
                difference = std::max(difference, static_cast<double>(std::abs(out[i] - in[i])));
            }
        }
    }
    EXPECT_GT(difference, 0.1) << sampleRate << " Hz, " << bufferFrames << " frames";
}

TEST(BeatFxPitchTest, PitchHasNoOldSoundAtTheNextOn) {
    for (const int rate : {44100, 48000, 96000}) {
        for (const int frames : {64, 1024}) {
            expectNoOldSoundAtTheNextOn(rate, frames);
        }
    }
}

// Frames from ON to the first frame where the shifted sound is clearly
// heard (the output differs from the 440 Hz input by more than 0.05), with
// a sine in. -1 if that does not happen in 1 s.
int framesToShiftedSound(Rig<BeatFxPitchEffect>* pRig, Sine* pSine) {
    const int n = pRig->bufferFrames();
    for (int start = 0; start < pRig->sampleRate(); start += n) {
        const auto in = pSine->next(n);
        const auto& out = pRig->run(in.data(),
                start == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        for (int i = 0; i < n * 2; ++i) {
            if (std::abs(out[i] - in[i]) > 0.05f) {
                return start + i / 2;
            }
        }
    }
    return -1;
}

void runOff(Rig<BeatFxPitchEffect>* pRig, Sine* pSine) {
    const auto in = pSine->next(pRig->bufferFrames());
    pRig->run(in.data(), EffectEnableState::Disabling);
}

// OFF, then ON again after 0.5 s: the shifted sound comes as fast as at
// the first ON (within one buffer), because the stretcher that played is
// reset outside the audio thread while the effect is off.
TEST(BeatFxPitchTest, PitchIsAsFastAtALaterOnAsAtTheFirstOn) {
    Rig<BeatFxPitchEffect> rig(kQuarter, 1.0);
    Sine sine(440, 0.5, rig.sampleRate());
    const int first = framesToShiftedSound(&rig, &sine);
    ASSERT_GT(first, 0);
    runOff(&rig, &sine);
    // 0.5 s off: the main thread resets the used stretcher.
    BeatFxPitchState::resetUsedStretchersNow();
    const int later = framesToShiftedSound(&rig, &sine);
    std::printf("PITCHTIME first=%d later=%d frames at %d Hz\n", first, later, rig.sampleRate());
    EXPECT_GT(later, 0);
    EXPECT_LE(later, first + rig.bufferFrames());
}

// A very fast OFF, ON, OFF, ON: at the second OFF the spare is not reset
// yet, so the drain is the fallback. No old sound comes back, and the
// shifted sound comes after the drain.
TEST(BeatFxPitchTest, PitchFastOffAndOnHasNoOldSound) {
    Rig<BeatFxPitchEffect> rig(kQuarter, 1.0);
    Sine sine(440, 0.5, rig.sampleRate());
    ASSERT_GT(framesToShiftedSound(&rig, &sine), 0);
    runOff(&rig, &sine);
    // ON again at once: the clean spare plays.
    const int fast = framesToShiftedSound(&rig, &sine);
    std::printf("PITCHTIME fast=%d frames at %d Hz\n", fast, rig.sampleRate());
    EXPECT_GT(fast, 0);
    runOff(&rig, &sine);
    // ON again at once: the first stretcher is not reset yet.
    const std::vector<float> silence(rig.samplesPerBuffer(), 0.0f);
    double oldPeak = 0;
    for (int b = 0; b < rig.sampleRate() / 2 / rig.bufferFrames(); ++b) {
        const auto& out = rig.run(silence.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        for (float v : out) {
            oldPeak = std::max(oldPeak, static_cast<double>(std::abs(v)));
        }
    }
    EXPECT_LE(oldPeak, 1e-6);
    // Both were used: after the reset both are clean again.
    runOff(&rig, &sine);
    EXPECT_EQ(1, BeatFxPitchState::resetUsedStretchersNow());
    const int after = framesToShiftedSound(&rig, &sine);
    EXPECT_GT(after, 0);
    EXPECT_LE(after, fast + rig.bufferFrames());
}

// The effect is unloaded (its state goes) while a reset is open: the reset
// does not reach the deleted state.
TEST(BeatFxPitchTest, PitchUnloadWhileAResetIsOpen) {
    {
        Rig<BeatFxPitchEffect> rig(kQuarter, 1.0);
        Sine sine(440, 0.5, rig.sampleRate());
        framesToShiftedSound(&rig, &sine);
        runOff(&rig, &sine);
    }
    EXPECT_EQ(0, BeatFxPitchState::resetUsedStretchersNow());
}

// With an application, the timer on the main thread does the reset while
// the effect is off.
TEST(BeatFxPitchTest, PitchTimerResetsTheUsedStretcher) {
    if (!QCoreApplication::instance()) {
        GTEST_SKIP() << "no application";
    }
    Rig<BeatFxPitchEffect> rig(kQuarter, 1.0);
    Sine sine(440, 0.5, rig.sampleRate());
    const int first = framesToShiftedSound(&rig, &sine);
    runOff(&rig, &sine);
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < 300) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    EXPECT_EQ(0, BeatFxPitchState::resetUsedStretchersNow());
    EXPECT_LE(framesToShiftedSound(&rig, &sine), first + rig.bufferFrames());
}
#endif

} // namespace
// End of AI-generated text.

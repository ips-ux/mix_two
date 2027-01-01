// AI-generated (Claude Code). Start of AI-generated text.
// Quality tests of the Mix Two BEAT FX: no step at ON, at OFF or on a BEAT
// change, finite output at 44.1, 48 and 96 kHz, mono in gives mono out, and
// silence in gives silence out. Each typed test runs for every BEAT FX.
// A "step" is the largest change from one sample to the next. The bounds are
// 1.5 times the largest step of the test sine itself, or of the effect's own
// steady sound, whichever is larger: a click is a step larger than both.
#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

#include "effects/backends/builtin/beatfxdelayeffect.h"
#include "effects/backends/builtin/beatfxdsp.h"
#include "effects/backends/builtin/beatfxechoeffect.h"
#include "effects/backends/builtin/beatfxenigmajeteffect.h"
#include "effects/backends/builtin/beatfxfilterechoeffect.h"
#include "effects/backends/builtin/beatfxfiltereffect.h"
#include "effects/backends/builtin/beatfxflangereffect.h"
#include "effects/backends/builtin/beatfxmobiuseffect.h"
#include "effects/backends/builtin/beatfxmtdelayeffect.h"
#include "effects/backends/builtin/beatfxnoiseeffect.h"
#include "effects/backends/builtin/beatfxreverseeffect.h"
#include "effects/backends/builtin/beatfxstretcheffect.h"
#ifdef __RUBBERBAND__
#include "effects/backends/builtin/beatfxpitcheffect.h"
#endif
#ifndef __MACAPPSTORE__
#include "effects/backends/builtin/beatfxreverbeffect.h"
#include "effects/backends/builtin/beatfxshimmerreverbeffect.h"
#endif
#include "effects/backends/builtin/beatfxrolleffect.h"
#include "effects/backends/builtin/beatfxspiraleffect.h"
#include "effects/backends/builtin/beatfxtranseffect.h"
#include "effects/backends/builtin/beatfxvinylbrakeeffect.h"
#include "test/beatfxtestrig.h"

namespace {

using beatfxtest::maxStep;
using beatfxtest::Noise;
using beatfxtest::Rig;
using beatfxtest::Sine;

constexpr int kRate = 48000;
constexpr double kBeatSeconds = 0.5; // 120 BPM
constexpr double kHz = 440;
constexpr double kAmplitude = 0.5;
constexpr double kBound = 1.5;
// Beat indexes of the nine-step list.
constexpr double kQuarter = 2;
constexpr double kHalf = 3;
constexpr double kOne = 4;

std::vector<float> lastFrame(const std::vector<float>& buffer) {
    const auto n = buffer.size();
    return {buffer[n - 2], buffer[n - 1]};
}

template<class Effect>
class BeatFxQualityTest : public ::testing::Test {};

using AllBeatFx = ::testing::Types<BeatFxLowCutEcho,
        BeatFxEcho,
        BeatFxMtDelayEffect,
        BeatFxSpiralEffect,
#ifndef __MACAPPSTORE__
        BeatFxReverbEffect,
#endif
        BeatFxTransEffect,
        BeatFxEnigmaJetEffect,
        BeatFxFlanger,
        BeatFxPhaser,
#ifdef __RUBBERBAND__
        BeatFxPitchEffect,
#endif
        BeatFxSlipRoll,
        BeatFxRoll,
        BeatFxMobiusSaw,
        BeatFxMobiusTri,
        BeatFxDelayEffect,
        BeatFxPingPongEffect,
        BeatFxVinylBrakeEffect,
        BeatFxFilterEffect,
        BeatFxHelixEffect,
        BeatFxHpfEcho,
        BeatFxLpfEcho,
        BeatFxBpfEcho,
        BeatFxCrushEcho,
        BeatFxUpEcho,
        BeatFxDownEcho,
        BeatFxSpiralUp,
        BeatFxSpiralDown,
        BeatFxNoiseEffect,
        BeatFxRevRollEffect,
        BeatFxRevDelayEffect,
        BeatFxStretchEffect
#ifndef __MACAPPSTORE__
        ,
        BeatFxReverbUp,
        BeatFxReverbDown
#endif
        >;

class BeatFxNames {
  public:
    template<typename T>
    static std::string GetName(int) {
        return T::getId().toStdString().substr(std::string("org.mixtwo.beatfx.").size());
    }
};

TYPED_TEST_SUITE(BeatFxQualityTest, AllBeatFx, BeatFxNames);

// Switch the effect off while it sounds: the last sample of the Disabling
// buffer must join the original sound that follows without a step.
TYPED_TEST(BeatFxQualityTest, NoStepAtOff) {
    Rig<TypeParam> rig(kQuarter, 1.0);
    rig.setGrid(kBeatSeconds);
    Sine sine(kHz, kAmplitude, kRate);
    const int n = rig.bufferFrames();
    std::vector<float> previous = {0, 0};
    double steady = 0;
    for (int b = 0; b < 40; ++b) {
        const auto in = sine.next(n);
        const auto& out = rig.run(in.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        if (b >= 30) {
            steady = std::max(steady, maxStep(out, previous.data()));
        }
        previous = lastFrame(out);
    }
    const auto in = sine.next(n);
    const auto off = rig.run(in.data(), EffectEnableState::Disabling);
    const double inside = maxStep(off, previous.data());
    const auto dry = sine.next(n);
    const auto last = lastFrame(off);
    const double edge = std::max(std::abs(dry[0] - last[0]), std::abs(dry[1] - last[1]));
    EXPECT_LE(edge, kBound * sine.maxStep());
    EXPECT_LE(inside, kBound * std::max(steady, sine.maxStep()));
}

// Switch the effect on: its first sample must join the original sound before
// it without a step. The sine is at its peak there, so a silent start shows.
TYPED_TEST(BeatFxQualityTest, NoStepAtOn) {
    Rig<TypeParam> rig(kQuarter, 1.0);
    rig.setGrid(kBeatSeconds);
    const int n = rig.bufferFrames();
    const double step = 2 * M_PI * kHz / kRate;
    Sine sine(kHz, kAmplitude, kRate, M_PI / 2 - 4 * n * step);
    std::vector<float> dry;
    for (int b = 0; b < 4; ++b) {
        dry = sine.next(n);
    }
    const auto before = lastFrame(dry);
    const auto in = sine.next(n);
    const auto on = rig.run(in.data(), EffectEnableState::Enabling);
    const double edge = std::max(std::abs(on[0] - before[0]), std::abs(on[1] - before[1]));
    EXPECT_LE(edge, kBound * sine.maxStep());
}

// A new BEAT value while the effect sounds (1/2 to 1 beat).
TYPED_TEST(BeatFxQualityTest, BeatChangeDoesNotClick) {
    if (TypeParam::getId() == QStringLiteral("org.mixtwo.beatfx.spiral")) {
        GTEST_SKIP() << "SPIRAL glides its pitch on a new BEAT value by design";
    }
    Rig<TypeParam> rig(kHalf, 1.0);
    rig.setGrid(kBeatSeconds);
    Sine sine(kHz, kAmplitude, kRate);
    const int n = rig.bufferFrames();
    std::vector<float> previous = {0, 0};
    double steady = 0;
    for (int b = 0; b < 300; ++b) {
        const auto in = sine.next(n);
        const auto& out = rig.run(in.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        if (b >= 280) {
            steady = std::max(steady, maxStep(out, previous.data()));
        }
        previous = lastFrame(out);
    }
    rig.setBeat(kOne);
    double change = 0;
    for (int b = 0; b < 16; ++b) {
        const auto in = sine.next(n);
        const auto& out = rig.run(in.data());
        change = std::max(change, maxStep(out, previous.data()));
        previous = lastFrame(out);
    }
    EXPECT_LE(change, kBound * std::max(steady, sine.maxStep()));
}

// Loud noise at three sample rates and two buffer sizes stays finite and
// bounded.
TYPED_TEST(BeatFxQualityTest, FiniteAtThreeSampleRates) {
    for (const int rate : {44100, 48000, 96000}) {
        for (const int frames : {64, 1024}) {
            Rig<TypeParam> rig(kOne, 1.0, rate, frames);
            rig.setGrid(kBeatSeconds);
            Noise noise(1.5);
            const int buffers = static_cast<int>(1.5 * rate / frames);
            bool finite = true;
            double peak = 0;
            for (int b = 0; b < buffers; ++b) {
                const auto in = noise.next(frames);
                const auto& out = rig.run(in.data(),
                        b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
                for (float v : out) {
                    finite = finite && std::isfinite(v);
                    peak = std::max(peak, static_cast<double>(std::abs(v)));
                }
            }
            EXPECT_TRUE(finite) << rate << " Hz, " << frames << " frames";
            EXPECT_LE(peak, 8.0) << rate << " Hz, " << frames << " frames";
        }
    }
}

// The same sound on both channels gives the same sound on both channels
// (mono compatible), except for the effects that are stereo by design.
TYPED_TEST(BeatFxQualityTest, MonoInGivesEqualChannels) {
    const QString id = TypeParam::getId();
    if (id == QStringLiteral("org.mixtwo.beatfx.pingpong") ||
            id.startsWith(QStringLiteral("org.mixtwo.beatfx.reverb"))) {
        GTEST_SKIP() << "stereo by design";
    }
    Rig<TypeParam> rig(kHalf, 1.0);
    rig.setGrid(kBeatSeconds);
    Sine sine(kHz, kAmplitude, kRate);
    double difference = 0;
    for (int b = 0; b < 200; ++b) {
        const auto in = sine.next(rig.bufferFrames());
        const auto& out = rig.run(in.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        for (int f = 0; f < rig.bufferFrames(); ++f) {
            difference = std::max(difference,
                    static_cast<double>(std::abs(out[f * 2] - out[f * 2 + 1])));
        }
    }
    EXPECT_LE(difference, 1e-6);
}

// Silence in gives silence out: no effect adds DC or noise, except MOBIUS
// and NOISE, which sound with no input by design.
TYPED_TEST(BeatFxQualityTest, SilenceInGivesSilenceOut) {
    if (TypeParam::getId().startsWith(QStringLiteral("org.mixtwo.beatfx.mobius")) ||
            TypeParam::getId() == QStringLiteral("org.mixtwo.beatfx.noise")) {
        GTEST_SKIP() << "sounds with no input by design";
    }
    Rig<TypeParam> rig(kOne, 1.0);
    rig.setGrid(kBeatSeconds);
    const std::vector<float> silence(rig.samplesPerBuffer(), 0.0f);
    double peak = 0;
    for (int b = 0; b < 200; ++b) {
        const auto& out = rig.run(silence.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        for (float v : out) {
            peak = std::max(peak, static_cast<double>(std::abs(v)));
        }
    }
    EXPECT_LE(peak, 1e-7);
}

// Sound in, OFF, then silence in with the effect ON again: no old sound
// comes back. The memory of an effect is cleared without a large write on
// the audio thread (a count of valid frames), so this proves that the count
// hides all old sound.
TYPED_TEST(BeatFxQualityTest, NoOldSoundAfterOffAndOn) {
    if (TypeParam::getId().startsWith(QStringLiteral("org.mixtwo.beatfx.mobius")) ||
            TypeParam::getId() == QStringLiteral("org.mixtwo.beatfx.noise")) {
        GTEST_SKIP() << "sounds with no input by design";
    }
    Rig<TypeParam> rig(kOne, 1.0);
    rig.setGrid(kBeatSeconds);
    Noise noise(0.8);
    const int n = rig.bufferFrames();
    const int soundBuffers = 3 * kRate / n;
    for (int b = 0; b < soundBuffers; ++b) {
        const auto in = noise.next(n);
        rig.run(in.data(), b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
    }
    const auto last = noise.next(n);
    rig.run(last.data(), EffectEnableState::Disabling);
    // While the effect is off the engine does not run it.
    const std::vector<float> silence(rig.samplesPerBuffer(), 0.0f);
    double peak = 0;
    for (int b = 0; b < 6 * kRate / n; ++b) {
        const auto& out = rig.run(silence.data(),
                b == 0 ? EffectEnableState::Enabling : EffectEnableState::Enabled);
        for (float v : out) {
            peak = std::max(peak, static_cast<double>(std::abs(v)));
        }
    }
    EXPECT_LE(peak, 1e-7);
}

// A clear at OFF or ON runs on the audio thread. It must not write the
// whole memory (up to 15 MB for VINYL BRAKE at 96 kHz): 100 clears take
// far less than one full write of the memory.
template<class State>
double hundredClearsMs(State* pState) {
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 100; ++i) {
        pState->clear();
    }
    const auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(end - start).count();
}

TEST(BeatFxDspTest, ClearDoesNotWriteTheWholeMemory) {
    const mixxx::EngineParameters parameters(mixxx::audio::SampleRate(96000), 1024);
    beatfx::DelayLine line;
    line.resize(parameters, 20.0);
    BeatFxRollState roll(parameters);
    BeatFxVinylBrakeState vinyl(parameters);
    BeatFxEchoState echo(parameters);
    // One full write of 20 s at 96 kHz (15 MB) took 0.09 to 0.22 ms here,
    // so 100 of them took 9 to 22 ms. 100 lazy clears take microseconds.
    EXPECT_LT(hundredClearsMs(&line), 1.0);
    EXPECT_LT(hundredClearsMs(&roll), 1.0);
    EXPECT_LT(hundredClearsMs(&vinyl), 1.0);
    EXPECT_LT(hundredClearsMs(&echo), 1.0);
}

TEST(BeatFxDspTest, DelayLineReadsSilenceBeforeWhatWasWrittenAfterAClear) {
    const mixxx::EngineParameters parameters(mixxx::audio::SampleRate(48000), 256);
    beatfx::DelayLine line;
    line.resize(parameters, 0.01);
    for (int i = 0; i < 1000; ++i) {
        line.write(1.0f, -1.0f);
    }
    line.clear();
    CSAMPLE l = 1, r = 1;
    line.read(100, &l, &r);
    EXPECT_FLOAT_EQ(0.0f, l);
    EXPECT_FLOAT_EQ(0.0f, r);
    for (int i = 0; i < 10; ++i) {
        line.write(0.5f, 0.25f);
    }
    line.read(10, &l, &r);
    EXPECT_FLOAT_EQ(0.5f, l);
    EXPECT_FLOAT_EQ(0.25f, r);
    // Half of frame 10 (new) and half of frame 11 (old, hidden).
    line.read(10.5, &l, &r);
    EXPECT_FLOAT_EQ(0.25f, l);
    line.read(11, &l, &r);
    EXPECT_FLOAT_EQ(0.0f, l);
    EXPECT_FLOAT_EQ(0.0f, r);
}

// ---- The shared parts ----

TEST(BeatFxDspTest, OnePoleTimeConstantDoesNotDependOnTheSampleRate) {
    const double seconds = 0.083;
    for (const double rate : {44100.0, 48000.0, 96000.0}) {
        const double coefficient = beatfx::onePoleCoefficient(seconds, rate);
        double value = 0;
        const int frames = static_cast<int>(std::lround(seconds * rate));
        for (int i = 0; i < frames; ++i) {
            value += (1.0 - value) * coefficient;
        }
        EXPECT_NEAR(1.0 - std::exp(-1.0), value, 0.001) << rate;
    }
}

TEST(BeatFxDspTest, FramesForFollowsTheSampleRate) {
    const double seconds = 64.0 / 48000.0;
    EXPECT_EQ(64, beatfx::framesFor(seconds, 48000));
    EXPECT_EQ(128, beatfx::framesFor(seconds, 96000));
    EXPECT_EQ(59, beatfx::framesFor(seconds, 44100));
    EXPECT_EQ(1, beatfx::framesFor(0, 48000));
}

TEST(BeatFxDspTest, FadeWetToDryEndsOnTheDrySound) {
    constexpr int kFrames = 8;
    std::vector<float> dry(kFrames * 2, 0.0f);
    std::vector<float> out(kFrames * 2, 1.0f);
    beatfx::fadeWetToDry(dry.data(), out.data(), kFrames, EffectEnableState::Disabling);
    EXPECT_FLOAT_EQ(1.0f - 1.0f / kFrames, out[0]);
    EXPECT_FLOAT_EQ(0.0f, out[kFrames * 2 - 1]);
    std::vector<float> on(kFrames * 2, 1.0f);
    beatfx::fadeWetToDry(dry.data(), on.data(), kFrames, EffectEnableState::Enabling);
    EXPECT_FLOAT_EQ(1.0f / kFrames, on[0]);
    EXPECT_FLOAT_EQ(1.0f, on[kFrames * 2 - 1]);
    std::vector<float> steady(kFrames * 2, 1.0f);
    beatfx::fadeWetToDry(dry.data(), steady.data(), kFrames, EffectEnableState::Enabled);
    EXPECT_FLOAT_EQ(1.0f, steady[0]);
}

TEST(BeatFxDspTest, TapCrossfaderUsesEqualPowerAndEndsOnTheNewDelay) {
    beatfx::TapCrossfader fader;
    fader.beginBuffer(1000, 256, kRate);
    EXPECT_DOUBLE_EQ(1000, fader.current());
    fader.beginBuffer(2000, 256, kRate);
    EXPECT_TRUE(fader.fading());
    const int fadeFrames = static_cast<int>(beatfx::TapCrossfader::kSeconds * kRate);
    for (int i = 0; i < fadeFrames + 2; ++i) {
        double a, b;
        CSAMPLE ga, gb;
        fader.next(&a, &b, &ga, &gb);
        EXPECT_NEAR(1.0, ga * ga + gb * gb, 1e-5);
    }
    EXPECT_FALSE(fader.fading());
    EXPECT_DOUBLE_EQ(2000, fader.current());
}

TEST(BeatFxDspTest, TapCrossfaderGlidesASmallChange) {
    beatfx::TapCrossfader fader;
    fader.beginBuffer(24000, 256, kRate);
    fader.beginBuffer(24100, 256, kRate);
    EXPECT_FALSE(fader.fading());
    for (int i = 0; i < 256; ++i) {
        double a, b;
        CSAMPLE ga, gb;
        fader.next(&a, &b, &ga, &gb);
        EXPECT_FLOAT_EQ(0.0f, gb);
    }
    EXPECT_NEAR(24100, fader.current(), 1e-6);
}

TEST(BeatFxDspTest, DeclickerRemovesTheStepAndFades) {
    beatfx::Declicker declicker;
    declicker.jump(0.5f, -0.5f, 0.0f, 0.0f);
    CSAMPLE l = 0, r = 0;
    declicker.apply(&l, &r, kRate);
    EXPECT_FLOAT_EQ(0.5f, l);
    EXPECT_FLOAT_EQ(-0.5f, r);
    for (int i = 0; i < kRate / 10; ++i) {
        l = r = 0;
        declicker.apply(&l, &r, kRate);
    }
    EXPECT_FLOAT_EQ(0.0f, l);
    EXPECT_FLOAT_EQ(0.0f, r);
}

} // namespace
// End of AI-generated text.

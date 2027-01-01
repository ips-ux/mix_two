// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the DJM-900NXS2 EQ and ISOLATOR mixer effects.
#include "effects/backends/builtin/djmeqeffect.h"

#include <gtest/gtest.h>

#include <QMap>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

#include "control/controlobject.h"
#include "effects/backends/effectmanifest.h"
#include "effects/backends/effectsbackendmanager.h"
#include "effects/defs.h"
#include "engine/effects/engineeffectparameter.h"
#include "engine/engine.h"
#include "test/mixxxtest.h"
#include "util/math.h"

namespace {

constexpr int kSampleRate = 44100;
constexpr SINT kFrames = 1024;
constexpr int kSettleBuffers = 40;
constexpr int kMeasureBuffers = 80;

enum Kill {
    kNoKill = 0,
    kKillLow = 1,
    kKillMid = 2,
    kKillHigh = 4,
};

class DjmEqEffectTest : public MixxxTest {
  protected:
    DjmEqEffectTest()
            : m_loFreq(ConfigKey(kMixerProfile, kLowEqFrequency)),
              m_hiFreq(ConfigKey(kMixerProfile, kHighEqFrequency)) {
        m_loFreq.set(246);
        m_hiFreq.set(2484);
    }

    /// Feeds a sine through the effect. The knob values change after
    /// switchBuffer buffers (if switchBuffer >= 0) and back after another
    /// switchLength buffers. Returns the level in dB of the measured part, and
    /// the largest step between two output samples in pMaxStep.
    template<class Effect, class State>
    double run(int sampleRate,
            double frequency,
            double low,
            double mid,
            double high,
            int kill = kNoKill,
            double* pMaxStep = nullptr,
            int switchBuffer = -1,
            int switchLength = 0,
            double switchedKnob = 0.0) {
        const mixxx::EngineParameters engineParameters(
                mixxx::audio::SampleRate(sampleRate), kFrames);
        Effect effect;
        State state(engineParameters);
        QMap<QString, EngineEffectParameterPointer> parameters;
        const EffectManifestPointer pManifest = Effect::getManifest();
        for (const auto& pParameter : pManifest->parameters()) {
            parameters.insert(pParameter->id(),
                    EngineEffectParameterPointer(new EngineEffectParameter(pParameter)));
        }
        effect.loadEngineEffectParameters(parameters);
        const auto set = [&](double lowValue, double midValue, double highValue) {
            parameters.value(QStringLiteral("low"))->setValue(lowValue);
            parameters.value(QStringLiteral("mid"))->setValue(midValue);
            parameters.value(QStringLiteral("high"))->setValue(highValue);
        };
        set(low, mid, high);
        parameters.value(QStringLiteral("killLow"))->setValue(kill & kKillLow ? 1.0 : 0.0);
        parameters.value(QStringLiteral("killMid"))->setValue(kill & kKillMid ? 1.0 : 0.0);
        parameters.value(QStringLiteral("killHigh"))->setValue(kill & kKillHigh ? 1.0 : 0.0);

        std::vector<CSAMPLE> input(kFrames * 2);
        std::vector<CSAMPLE> output(kFrames * 2);
        double inputPower = 0;
        double outputPower = 0;
        double maxStep = 0;
        CSAMPLE last = 0;
        SINT frame = 0;
        for (int buffer = 0; buffer < kSettleBuffers + kMeasureBuffers; ++buffer) {
            if (buffer == switchBuffer) {
                set(switchedKnob, switchedKnob, switchedKnob);
            } else if (buffer == switchBuffer + switchLength) {
                set(low, mid, high);
            }
            for (SINT i = 0; i < kFrames; ++i, ++frame) {
                const auto value = static_cast<CSAMPLE>(
                        0.5 * std::sin(2 * M_PI * frequency * frame / sampleRate));
                input[i * 2] = value;
                input[i * 2 + 1] = value;
            }
            effect.processChannel(&state,
                    input.data(),
                    output.data(),
                    engineParameters,
                    EffectEnableState::Enabled,
                    GroupFeatureState());
            if (buffer >= kSettleBuffers) {
                for (SINT i = 0; i < kFrames * 2; ++i) {
                    inputPower += input[i] * input[i];
                    outputPower += output[i] * output[i];
                }
            }
            if (buffer >= kSettleBuffers / 2) {
                for (SINT i = 0; i < kFrames; ++i) {
                    maxStep = std::max(maxStep, static_cast<double>(std::fabs(output[i * 2] - last)));
                    last = output[i * 2];
                }
            } else {
                last = output[(kFrames - 1) * 2];
            }
        }
        if (pMaxStep) {
            *pMaxStep = maxStep;
        }
        if (outputPower == 0) {
            return -400;
        }
        return ratio2db(std::sqrt(outputPower / inputPower));
    }

    double eqDb(double frequency, double low, double mid, double high, int kill = kNoKill) {
        return run<DjmEqEffect, DjmEqGroupState>(kSampleRate, frequency, low, mid, high, kill);
    }

    double isolatorDb(double frequency, double low, double mid, double high, int rate = kSampleRate) {
        return run<DjmIsolatorEffect, DjmIsolatorGroupState>(rate, frequency, low, mid, high);
    }

    ControlObject m_loFreq;
    ControlObject m_hiFreq;
};

TEST_F(DjmEqEffectTest, KnobLawMatchesTheManualRange) {
    EXPECT_DOUBLE_EQ(1.0, djmEqKnobToGain(0.5, false));
    EXPECT_NEAR(-26.0, ratio2db(djmEqKnobToGain(0.0, false)), 1e-9);
    EXPECT_NEAR(-13.0, ratio2db(djmEqKnobToGain(0.25, false)), 1e-9);
    EXPECT_NEAR(6.0, ratio2db(djmEqKnobToGain(1.0, false)), 1e-9);
    EXPECT_NEAR(3.0, ratio2db(djmEqKnobToGain(0.75, false)), 1e-9);
}

TEST_F(DjmEqEffectTest, IsolatorKnobLawCutsFullyAtTheLeftEnd) {
    EXPECT_DOUBLE_EQ(0.0, djmEqKnobToGain(0.0, true));
    EXPECT_NEAR(-40.0, ratio2db(djmEqKnobToGain(1e-9, true)), 1e-6);
    EXPECT_DOUBLE_EQ(1.0, djmEqKnobToGain(0.5, true));
    EXPECT_NEAR(6.0, ratio2db(djmEqKnobToGain(1.0, true)), 1e-9);
}

TEST_F(DjmEqEffectTest, CentreIsUnity) {
    EXPECT_NEAR(0.0, eqDb(1000, 0.5, 0.5, 0.5), 0.05);
    EXPECT_NEAR(0.0, eqDb(60, 0.5, 0.5, 0.5), 0.05);
    EXPECT_NEAR(0.0, isolatorDb(1000, 0.5, 0.5, 0.5), 0.05);
}

TEST_F(DjmEqEffectTest, FullLeftCutsTheBandBy26Db) {
    EXPECT_NEAR(-26.0, eqDb(30, 0.0, 0.5, 0.5), 1.5);
    EXPECT_NEAR(-26.0, eqDb(12000, 0.5, 0.5, 0.0), 1.5);
    // The other bands stay.
    EXPECT_NEAR(0.0, eqDb(12000, 0.0, 0.5, 0.5), 1.0);
}

TEST_F(DjmEqEffectTest, FullRightBoostsTheBandBy6Db) {
    EXPECT_NEAR(6.0, eqDb(30, 1.0, 0.5, 0.5), 1.0);
    EXPECT_NEAR(6.0, eqDb(12000, 0.5, 0.5, 1.0), 1.0);
}

// The kill buttons of the EQ. The EQ splits the bands by subtraction
// (Bessel LV-mix), so a kill leaves a rest of the band: about -46 dB (low,
// 30 Hz), -29 dB (mid, 1 kHz) and -51 dB (high, 12 kHz). A deeper kill needs
// other filters, and these change the sound of the EQ. The test prints what
// each kill reaches and keeps it from getting worse.
TEST_F(DjmEqEffectTest, KillButtonsOfTheEq) {
    const double low = eqDb(30, 0.5, 0.5, 0.5, kKillLow);
    const double mid = eqDb(1000, 0.5, 0.5, 0.5, kKillMid);
    const double high = eqDb(12000, 0.5, 0.5, 0.5, kKillHigh);
    std::cout << "EQ kill: low at 30 Hz " << low << " dB, mid at 1 kHz " << mid
              << " dB, high at 12 kHz " << high << " dB" << std::endl;
    EXPECT_LT(low, -45.0);
    EXPECT_LT(mid, -28.0);
    EXPECT_LT(high, -50.0);
}

class DjmIsolatorRateTest : public DjmEqEffectTest,
                            public testing::WithParamInterface<int> {};

// Each band at 0 removes its own band, the other bands stay.
TEST_P(DjmIsolatorRateTest, EachBandAtZeroCutsMoreThan60Db) {
    const int rate = GetParam();
    const double low = isolatorDb(30, 0.0, 0.5, 0.5, rate);
    const double mid = isolatorDb(1000, 0.5, 0.0, 0.5, rate);
    const double high = isolatorDb(12000, 0.5, 0.5, 0.0, rate);
    std::cout << "Isolator at " << rate << " Hz: low at 30 Hz " << low
              << " dB, mid at 1 kHz " << mid << " dB, high at 12 kHz " << high
              << " dB" << std::endl;
    EXPECT_LT(low, -60.0);
    EXPECT_LT(mid, -60.0);
    EXPECT_LT(high, -60.0);
    EXPECT_NEAR(0.0, isolatorDb(12000, 0.0, 0.5, 0.5, rate), 0.5);
    EXPECT_NEAR(0.0, isolatorDb(30, 0.5, 0.0, 0.0, rate), 0.5);
}

TEST_P(DjmIsolatorRateTest, KillButtonsCutMoreThan60Db) {
    const int rate = GetParam();
    EXPECT_LT((run<DjmIsolatorEffect, DjmIsolatorGroupState>(
                      rate, 30, 0.5, 0.5, 0.5, kKillLow)),
            -60.0);
    EXPECT_LT((run<DjmIsolatorEffect, DjmIsolatorGroupState>(
                      rate, 1000, 0.5, 0.5, 0.5, kKillMid)),
            -60.0);
    EXPECT_LT((run<DjmIsolatorEffect, DjmIsolatorGroupState>(
                      rate, 12000, 0.5, 0.5, 0.5, kKillHigh)),
            -60.0);
}

TEST_P(DjmIsolatorRateTest, AllBandsAtZeroAreSilent) {
    const int rate = GetParam();
    for (const double frequency : {30.0, 1000.0, 12000.0}) {
        EXPECT_LT(isolatorDb(frequency, 0.0, 0.0, 0.0, rate), -140.0) << frequency;
    }
}

TEST_P(DjmIsolatorRateTest, CentreIsFlatFrom20HzTo18kHz) {
    const int rate = GetParam();
    for (const double frequency :
            {20.0, 40.0, 100.0, 200.0, 246.0, 300.0, 500.0, 1000.0,
                    2000.0, 2484.0, 3000.0, 5000.0, 10000.0, 15000.0, 18000.0}) {
        EXPECT_NEAR(0.0, isolatorDb(frequency, 0.5, 0.5, 0.5, rate), 0.5) << frequency;
    }
}

// A band that goes to 0 and back: the gain ramps over one buffer, so no
// output step is much larger than the slope of the sine itself.
TEST_P(DjmIsolatorRateTest, NoClickWhenABandGoesToZeroAndBack) {
    const int rate = GetParam();
    for (const double frequency : {60.0, 1000.0, 8000.0}) {
        double steadyStep = 0;
        run<DjmIsolatorEffect, DjmIsolatorGroupState>(
                rate, frequency, 0.5, 0.5, 0.5, kNoKill, &steadyStep);
        double switchedStep = 0;
        run<DjmIsolatorEffect, DjmIsolatorGroupState>(rate,
                frequency,
                0.5,
                0.5,
                0.5,
                kNoKill,
                &switchedStep,
                kSettleBuffers,
                10,
                0.0);
        // A hard switch of the 0.5 sine would give a step of up to 0.5.
        EXPECT_LT(switchedStep, steadyStep + 0.002) << frequency;
    }
}

INSTANTIATE_TEST_SUITE_P(SampleRates,
        DjmIsolatorRateTest,
        testing::Values(44100, 48000, 96000));

TEST_F(DjmEqEffectTest, ParameterOrderMatchesTheMapping) {
    const QStringList expected = {QStringLiteral("low"),
            QStringLiteral("killLow"),
            QStringLiteral("mid"),
            QStringLiteral("killMid"),
            QStringLiteral("high"),
            QStringLiteral("killHigh")};
    for (const auto& pManifest : {DjmEqEffect::getManifest(), DjmIsolatorEffect::getManifest()}) {
        QStringList ids;
        for (const auto& pParameter : pManifest->parameters()) {
            ids.append(pParameter->id());
        }
        EXPECT_EQ(expected, ids);
        EXPECT_TRUE(pManifest->isMixingEQ());
        EXPECT_DOUBLE_EQ(0.5, pManifest->parameters().at(0)->getDefault());
        EXPECT_DOUBLE_EQ(0.0, pManifest->parameters().at(0)->getMinimum());
        EXPECT_DOUBLE_EQ(1.0, pManifest->parameters().at(0)->getMaximum());
    }
}

TEST_F(DjmEqEffectTest, BothEffectsAreRegistered) {
    EffectsBackendManager backends;
    EXPECT_FALSE(backends.getManifest(DjmEqEffect::getId(), EffectBackendType::BuiltIn).isNull());
    EXPECT_FALSE(backends.getManifest(DjmIsolatorEffect::getId(), EffectBackendType::BuiltIn)
                    .isNull());
    EXPECT_EQ(QStringLiteral("org.mixtwo.eq.djm900nxs2"), DjmEqEffect::getId());
    EXPECT_EQ(QStringLiteral("org.mixtwo.eq.isolator"), DjmIsolatorEffect::getId());
}

} // namespace
// End of AI-generated text.

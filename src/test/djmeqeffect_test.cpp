// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the DJM-900NXS2 EQ and ISOLATOR mixer effects.
#include "effects/backends/builtin/djmeqeffect.h"

#include <gtest/gtest.h>

#include <QMap>
#include <QStringList>
#include <cmath>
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
constexpr int kMeasureBuffers = 40;

class DjmEqEffectTest : public MixxxTest {
  protected:
    DjmEqEffectTest()
            : m_loFreq(ConfigKey(kMixerProfile, kLowEqFrequency)),
              m_hiFreq(ConfigKey(kMixerProfile, kHighEqFrequency)),
              m_engineParameters(mixxx::audio::SampleRate(kSampleRate), kFrames) {
        m_loFreq.set(246);
        m_hiFreq.set(2484);
    }

    template<class Effect, class State>
    double gainDb(double frequency, double low, double mid, double high, bool killLow = false) {
        Effect effect;
        State state(m_engineParameters);
        QMap<QString, EngineEffectParameterPointer> parameters;
        const EffectManifestPointer pManifest = Effect::getManifest();
        for (const auto& pParameter : pManifest->parameters()) {
            parameters.insert(pParameter->id(),
                    EngineEffectParameterPointer(new EngineEffectParameter(pParameter)));
        }
        effect.loadEngineEffectParameters(parameters);
        parameters.value(QStringLiteral("low"))->setValue(low);
        parameters.value(QStringLiteral("mid"))->setValue(mid);
        parameters.value(QStringLiteral("high"))->setValue(high);
        parameters.value(QStringLiteral("killLow"))->setValue(killLow ? 1.0 : 0.0);

        std::vector<CSAMPLE> input(kFrames * 2);
        std::vector<CSAMPLE> output(kFrames * 2);
        double inputPower = 0;
        double outputPower = 0;
        SINT frame = 0;
        for (int buffer = 0; buffer < kSettleBuffers + kMeasureBuffers; ++buffer) {
            for (SINT i = 0; i < kFrames; ++i, ++frame) {
                const auto value = static_cast<CSAMPLE>(
                        0.5 * std::sin(2 * M_PI * frequency * frame / kSampleRate));
                input[i * 2] = value;
                input[i * 2 + 1] = value;
            }
            effect.processChannel(&state,
                    input.data(),
                    output.data(),
                    m_engineParameters,
                    EffectEnableState::Enabled,
                    GroupFeatureState());
            if (buffer >= kSettleBuffers) {
                for (SINT i = 0; i < kFrames * 2; ++i) {
                    inputPower += input[i] * input[i];
                    outputPower += output[i] * output[i];
                }
            }
        }
        return ratio2db(std::sqrt(outputPower / inputPower));
    }

    double eqDb(double frequency, double low, double mid, double high, bool killLow = false) {
        return gainDb<DjmEqEffect, DjmEqGroupState>(frequency, low, mid, high, killLow);
    }

    double isolatorDb(double frequency, double low, double mid, double high) {
        return gainDb<DjmIsolatorEffect, DjmIsolatorGroupState>(frequency, low, mid, high);
    }

    ControlObject m_loFreq;
    ControlObject m_hiFreq;
    mixxx::EngineParameters m_engineParameters;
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

TEST_F(DjmEqEffectTest, KillButtonStillKills) {
    EXPECT_LT(eqDb(30, 0.5, 0.5, 0.5, true), -30.0);
}

TEST_F(DjmEqEffectTest, IsolatorFullLeftRemovesTheBand) {
    EXPECT_LT(isolatorDb(30, 0.0, 0.5, 0.5), -30.0);
    EXPECT_NEAR(0.0, isolatorDb(12000, 0.0, 0.5, 0.5), 1.0);
}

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

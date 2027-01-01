// AI-generated (Claude Code). Start of AI-generated text.
// Tests of the fade that EngineEffect adds when an effect is switched on or
// off and the effect does not fade itself (effectRampsFromDry is false).
// Switching on must go from the dry sound to the effect sound, switching off
// from the effect sound to the dry sound, with no step at either edge of the
// fade buffer. For an effect whose output the chain adds to the dry sound
// (addDryToWet), the effect's own output fades from and to silence.
#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "effects/backends/builtin/gaineffect.h"
#include "effects/backends/effectsbackendmanager.h"
#include "engine/channelhandle.h"
#include "engine/effects/engineeffect.h"
#include "engine/effects/groupfeaturestate.h"
#include "engine/effects/message.h"
#include "test/mixxxtest.h"
#include "util/messagepipe.h"
#include "util/samplebuffer.h"

namespace {

constexpr int kFrames = 256;
constexpr int kSamples = kFrames * 2;
constexpr CSAMPLE kDry = 0.5f;
constexpr double kGainDb = -24.0;
const CSAMPLE kWet = kDry * static_cast<CSAMPLE>(std::pow(10.0, kGainDb / 20.0));

class EngineEffectFadeTest : public MixxxTest {
  protected:
    // GainEffect with the engine fade switched on (effectRampsFromDry false).
    void makeEffect(bool addDryToWet) {
        m_pBackendManager = EffectsBackendManagerPointer(new EffectsBackendManager());
        const ChannelHandleAndGroup input(
                m_factory.getOrCreateHandle(QStringLiteral("[Channel1]")),
                QStringLiteral("[Channel1]"));
        const ChannelHandleAndGroup output(
                m_factory.getOrCreateHandle(QStringLiteral("[Master]")),
                QStringLiteral("[Master]"));
        m_input = input.handle();
        m_output = output.handle();
        EffectManifestPointer pManifest = GainEffect::getManifest();
        pManifest->setBackendType(EffectBackendType::BuiltIn);
        pManifest->setEffectRampsFromDry(false);
        pManifest->setAddDryToWet(addDryToWet);
        const QSet<ChannelHandleAndGroup> inputs = {input};
        const QSet<ChannelHandleAndGroup> outputs = {output};
        m_pEffect = std::make_unique<EngineEffect>(
                pManifest, m_pBackendManager, inputs, inputs, outputs);

        EffectsRequest gain;
        gain.type = EffectsRequest::SET_PARAMETER_PARAMETERS;
        gain.SetParameterParameters.iParameter = 0;
        gain.value = kGainDb;
        m_pEffect->processEffectsRequest(gain, &m_responsePipe);
    }

    void setEnabled(bool enabled) {
        EffectsRequest request;
        request.type = EffectsRequest::SET_EFFECT_PARAMETERS;
        request.SetEffectParameters.enabled = enabled;
        m_pEffect->processEffectsRequest(request, &m_responsePipe);
    }

    // One buffer of constant input; the output is appended to m_out.
    void run() {
        mixxx::SampleBuffer in(kSamples);
        mixxx::SampleBuffer out(kSamples);
        for (int i = 0; i < kSamples; ++i) {
            in[i] = kDry;
            out[i] = 0;
        }
        m_pEffect->process(m_input,
                m_output,
                in.data(),
                out.data(),
                kSamples,
                mixxx::audio::SampleRate(48000),
                EffectEnableState::Enabled,
                GroupFeatureState());
        for (int i = 0; i < kSamples; ++i) {
            m_out.push_back(out[i]);
        }
    }

    // The largest change from one frame to the next, both channels.
    float largestStep() const {
        float result = 0;
        for (std::size_t i = 2; i < m_out.size(); ++i) {
            result = std::max(result, std::abs(m_out[i] - m_out[i - 2]));
        }
        return result;
    }

    ChannelHandleFactory m_factory;
    ChannelHandle m_input;
    ChannelHandle m_output;
    EffectsBackendManagerPointer m_pBackendManager;
    std::pair<EffectsRequestPipe, EffectsResponsePipe> m_pipes =
            makeTwoWayMessagePipe<EffectsRequest*, EffectsResponse>(16, 16);
    EffectsResponsePipe& m_responsePipe = m_pipes.second;
    std::unique_ptr<EngineEffect> m_pEffect;
    std::vector<float> m_out;
};

// The fade moves the output by (wet - dry) over one buffer; GainEffect's own
// gain ramp moves it by the same amount again. So a step of more than three
// times (wet - dry) / frames is a jump, not a fade.
const float kFadeStep = 3.0f * (kDry - kWet) / kFrames;

TEST_F(EngineEffectFadeTest, SwitchingOnFadesFromDryToWet) {
    makeEffect(false);
    setEnabled(true);
    run(); // the fade buffer
    run(); // fully on
    EXPECT_NEAR(kDry, m_out[0], 1e-6);
    EXPECT_NEAR(kDry, m_out[1], 1e-6);
    // The last frame of the fade buffer is (almost) the effect sound.
    EXPECT_NEAR(kWet, m_out[kSamples - 2], kFadeStep);
    EXPECT_NEAR(kWet, m_out[kSamples], 1e-6);
    EXPECT_LE(largestStep(), kFadeStep);
}

TEST_F(EngineEffectFadeTest, SwitchingOffFadesFromWetToDry) {
    makeEffect(false);
    setEnabled(true);
    run();
    run();
    m_out.clear();
    setEnabled(false);
    run(); // the fade buffer
    EXPECT_NEAR(kWet, m_out[0], kFadeStep);
    EXPECT_NEAR(kDry, m_out[kSamples - 2], kFadeStep);
    EXPECT_LE(largestStep(), kFadeStep);
}

TEST_F(EngineEffectFadeTest, AddDryToWetEffectFadesInFromSilence) {
    makeEffect(true);
    setEnabled(true);
    run();
    run();
    // The chain adds the dry sound, so the effect's part starts at zero.
    EXPECT_NEAR(0.0f, m_out[0], kFadeStep);
    EXPECT_NEAR(kWet, m_out[kSamples - 2], kFadeStep);
    EXPECT_NEAR(kWet, m_out[kSamples], 1e-6);
    EXPECT_LE(largestStep(), kFadeStep);
}

TEST_F(EngineEffectFadeTest, AddDryToWetEffectFadesOutToSilence) {
    makeEffect(true);
    setEnabled(true);
    run();
    run();
    m_out.clear();
    setEnabled(false);
    run();
    EXPECT_NEAR(kWet, m_out[0], kFadeStep);
    EXPECT_NEAR(0.0f, m_out[kSamples - 2], kFadeStep);
    EXPECT_LE(largestStep(), kFadeStep);
}

} // namespace
// End of AI-generated text.

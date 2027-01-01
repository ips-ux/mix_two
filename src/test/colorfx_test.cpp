// AI-generated (Claude Code). Start of AI-generated text.
// Tests of the sound of the Mix Two SOUND COLOR FX DUB ECHO, SWEEP, NOISE and
// FILTER: the centre of the COLOR knob is a true bypass, the effect fades in
// from the centre without a step, a fast turn glides instead of jumping, and
// the engine does the on / off fade.
#include <gtest/gtest.h>

#include <QMap>
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

#include "effects/backends/builtin/colorfxdubechoeffect.h"
#include "effects/backends/builtin/colorfxfiltereffect.h"
#include "effects/backends/builtin/colorfxsweepeffect.h"
#include "engine/effects/engineeffectparameter.h"
#include "engine/effects/groupfeaturestate.h"
#include "util/samplebuffer.h"

namespace {

template<class Effect>
struct StateOf;
template<>
struct StateOf<ColorFxDubEchoEffect> {
    using type = ColorFxDubEchoState;
};
template<bool Noise>
struct StateOf<ColorFxFilterEffect<Noise>> {
    using type = ColorFxFilterState;
};
template<>
struct StateOf<ColorFxSweepEffect> {
    using type = ColorFxSweepState;
};

template<class Effect>
class ColorRig {
  public:
    explicit ColorRig(int sampleRate = 48000, int frames = 256)
            : m_engineParameters(mixxx::audio::SampleRate(sampleRate), frames),
              m_state(m_engineParameters),
              m_input(m_engineParameters.samplesPerBuffer()),
              m_output(m_engineParameters.samplesPerBuffer()) {
        const auto pManifest = Effect::getManifest();
        QMap<QString, EngineEffectParameterPointer> parameters;
        for (const auto& pParameter : pManifest->parameters()) {
            parameters.insert(pParameter->id(),
                    EngineEffectParameterPointer(new EngineEffectParameter(pParameter)));
        }
        m_pColor = parameters.value(QStringLiteral("color"));
        m_pColor->setValue(0.5);
        m_effect.loadEngineEffectParameters(parameters);
        setBeatSeconds(0.5);
    }

    void setColor(double color) {
        m_pColor->setValue(color);
    }
    void setBeatSeconds(double seconds) {
        m_groupFeatures.beat_length = GroupFeatureBeatLength{seconds, 1.0};
    }
    int frames() const {
        return m_engineParameters.framesPerBuffer();
    }

    // Runs one buffer. `signal(frame)` gives the input of a frame (the same
    // on both channels); the frame count goes on from buffer to buffer.
    void run(const std::function<float(int)>& signal) {
        const int n = frames();
        for (int f = 0; f < n; ++f) {
            const float value = signal(m_frame + f);
            m_input[f * 2] = value;
            m_input[f * 2 + 1] = value;
        }
        m_effect.processChannel(&m_state,
                m_input.data(),
                m_output.data(),
                m_engineParameters,
                EffectEnableState::Enabled,
                m_groupFeatures);
        for (int i = 0; i < n * 2; ++i) {
            in.push_back(m_input[i]);
            out.push_back(m_output[i]);
        }
        m_frame += n;
    }

    std::vector<float> in;
    std::vector<float> out;

  private:
    mixxx::EngineParameters m_engineParameters;
    Effect m_effect;
    typename StateOf<Effect>::type m_state;
    GroupFeatureState m_groupFeatures;
    mixxx::SampleBuffer m_input;
    mixxx::SampleBuffer m_output;
    EngineEffectParameterPointer m_pColor;
    int m_frame = 0;
};

std::function<float(int)> sine(double hz, double amplitude, int sampleRate = 48000) {
    return [hz, amplitude, sampleRate](int frame) {
        return static_cast<float>(amplitude * std::sin(2.0 * M_PI * hz * frame / sampleRate));
    };
}

// The largest change from one frame to the next of one channel, in the
// samples [begin, end) of an interleaved buffer.
float largestStep(const std::vector<float>& v, std::size_t begin = 2, std::size_t end = 0) {
    if (end == 0) {
        end = v.size();
    }
    float result = 0;
    for (std::size_t i = std::max<std::size_t>(begin, 2); i < end; ++i) {
        result = std::max(result, std::abs(v[i] - v[i - 2]));
    }
    return result;
}

double rms(const std::vector<float>& v, std::size_t begin, std::size_t end) {
    double sum = 0;
    for (std::size_t i = begin; i < end; ++i) {
        sum += static_cast<double>(v[i]) * v[i];
    }
    return std::sqrt(sum / static_cast<double>(end - begin));
}

template<class Effect>
void expectCentreIsBitExact() {
    ColorRig<Effect> rig;
    rig.setColor(0.5);
    for (int b = 0; b < 20; ++b) {
        rig.run(sine(700, 1.5)); // hotter than full scale
    }
    for (std::size_t i = 0; i < rig.out.size(); ++i) {
        ASSERT_EQ(rig.in[i], rig.out[i]) << "sample " << i;
    }
}

// COLOR moves slowly from a little left of the centre to a little right of
// it. The effect must come in gradually: no step larger than the input's
// own largest step plus 10 %.
template<class Effect>
void expectNoStepAcrossTheCentre() {
    ColorRig<Effect> rig;
    const int buffers = 188; // about one second
    for (int b = 0; b < buffers; ++b) {
        rig.setColor(0.47 + 0.06 * b / (buffers - 1));
        rig.run(sine(1000, 0.5));
    }
    EXPECT_LE(largestStep(rig.out), 1.1f * largestStep(rig.in) + 0.005f);
}

template<class Effect>
bool allFinite(const std::vector<float>& v, float limit) {
    return std::all_of(v.begin(), v.end(), [limit](float x) {
        return std::isfinite(x) && std::abs(x) < limit;
    });
}

template<class Effect>
void expectFiniteAtEveryRate() {
    for (const int rate : {44100, 48000, 96000}) {
        ColorRig<Effect> rig(rate, 512);
        rig.setBeatSeconds(0.45);
        for (const double color : {0.0, 0.25, 0.5, 0.75, 1.0, 0.5}) {
            rig.setColor(color);
            for (int b = 0; b < 20; ++b) {
                rig.run(sine(230, 4.0, rate));
            }
            for (int b = 0; b < 20; ++b) {
                rig.run([](int) { return 0.0f; });
            }
        }
        EXPECT_TRUE(allFinite<Effect>(rig.out, 50.0f)) << "rate " << rate;
    }
}

} // namespace

TEST(ColorFxTest, ManifestsLeaveTheFadeToTheEngine) {
    for (const auto& pManifest : {ColorFxDubEchoEffect::getManifest(),
                 ColorFxSweepEffect::getManifest(),
                 ColorFxNoise::getManifest(),
                 ColorFxFilter::getManifest()}) {
        EXPECT_FALSE(pManifest->effectRampsFromDry()) << pManifest->id().toStdString();
        EXPECT_FALSE(pManifest->addDryToWet()) << pManifest->id().toStdString();
    }
}

TEST(ColorFxTest, FilterCentreIsBitExactWithHotInput) {
    expectCentreIsBitExact<ColorFxFilter>();
}

TEST(ColorFxTest, SweepCentreIsBitExactWithHotInput) {
    expectCentreIsBitExact<ColorFxSweepEffect>();
}

TEST(ColorFxTest, NoiseCentreIsBitExactWithHotInput) {
    expectCentreIsBitExact<ColorFxNoise>();
}

TEST(ColorFxTest, DubEchoCentreIsBitExactAfterTheTail) {
    ColorRig<ColorFxDubEchoEffect> rig;
    rig.setBeatSeconds(0.01);
    rig.setColor(1.0);
    for (int b = 0; b < 20; ++b) {
        rig.run(sine(5000, 0.5));
    }
    rig.setColor(0.5);
    for (int b = 0; b < 400; ++b) {
        rig.run(sine(5000, 0.5));
    }
    const std::size_t from = rig.out.size();
    for (int b = 0; b < 10; ++b) {
        rig.run(sine(700, 1.5));
    }
    for (std::size_t i = from; i < rig.out.size(); ++i) {
        ASSERT_EQ(rig.in[i], rig.out[i]) << "sample " << i;
    }
}

TEST(ColorFxTest, FilterHasNoStepAcrossTheCentre) {
    expectNoStepAcrossTheCentre<ColorFxFilter>();
}

TEST(ColorFxTest, SweepHasNoStepAcrossTheCentre) {
    expectNoStepAcrossTheCentre<ColorFxSweepEffect>();
}

TEST(ColorFxTest, DubEchoHasNoStepAcrossTheCentre) {
    expectNoStepAcrossTheCentre<ColorFxDubEchoEffect>();
}

// A jump of the knob from the centre to the end glides: in the first
// millisecond most of the sound is still there; after 200 ms the full
// effect is on.
TEST(ColorFxTest, FilterKnobJumpGlides) {
    ColorRig<ColorFxFilter> rig;
    for (int b = 0; b < 10; ++b) {
        rig.run(sine(200, 0.5));
    }
    rig.setColor(1.0); // high-pass at the top
    const std::size_t jump = rig.out.size();
    for (int b = 0; b < 40; ++b) {
        rig.run(sine(200, 0.5));
    }
    const std::size_t oneMs = 48 * 2;
    EXPECT_GE(rms(rig.out, jump, jump + oneMs), 0.5 * rms(rig.in, jump, jump + oneMs));
    const std::size_t end = rig.out.size();
    EXPECT_LE(rms(rig.out, end - 512, end), 0.05 * rms(rig.in, end - 512, end));
}

TEST(ColorFxTest, SweepKnobJumpGlides) {
    ColorRig<ColorFxSweepEffect> rig;
    for (int b = 0; b < 10; ++b) {
        rig.run(sine(100, 0.5));
    }
    rig.setColor(1.0); // the narrowest band-pass
    const std::size_t jump = rig.out.size();
    for (int b = 0; b < 40; ++b) {
        rig.run(sine(100, 0.5));
    }
    const std::size_t oneMs = 48 * 2;
    EXPECT_GE(rms(rig.out, jump, jump + oneMs), 0.5 * rms(rig.in, jump, jump + oneMs));
    const std::size_t end = rig.out.size();
    EXPECT_LE(rms(rig.out, end - 512, end), 0.1 * rms(rig.in, end - 512, end));
}

// A little to the right of the centre, the band-pass is still wide: the
// level changes by less than 1 dB.
TEST(ColorFxTest, SweepRightStartsNearDry) {
    ColorRig<ColorFxSweepEffect> rig;
    rig.setColor(0.52);
    const auto twoTones = [](int frame) {
        return sine(100, 0.3)(frame) + sine(5000, 0.3)(frame);
    };
    for (int b = 0; b < 50; ++b) {
        rig.run(twoTones);
    }
    const std::size_t end = rig.out.size();
    const std::size_t begin = end - 10 * 256 * 2;
    const double ratio = rms(rig.out, begin, end) / rms(rig.in, begin, end);
    EXPECT_GE(ratio, std::pow(10.0, -1.0 / 20));
    EXPECT_LE(ratio, std::pow(10.0, 1.0 / 20));
}

// A tempo change moves the echo time with a glide: the echo changes by no
// more from one frame to the next than its own pitch allows (plus 20 %).
TEST(ColorFxTest, DubEchoTempoChangeGlides) {
    ColorRig<ColorFxDubEchoEffect> rig;
    rig.setColor(1.0);
    rig.setBeatSeconds(0.02);
    for (int b = 0; b < 100; ++b) {
        rig.run(sine(5000, 0.2));
    }
    rig.setBeatSeconds(0.018);
    const std::size_t change = rig.out.size();
    for (int b = 0; b < 50; ++b) {
        rig.run(sine(5000, 0.2));
    }
    std::vector<float> echo;
    float peak = 0;
    for (std::size_t i = change - 2; i < rig.out.size(); ++i) {
        echo.push_back(rig.out[i] - rig.in[i]);
        peak = std::max(peak, std::abs(echo.back()));
    }
    const float omega = static_cast<float>(2.0 * M_PI * 5000 / 48000);
    EXPECT_GT(peak, 0.05f);
    // Each step is compared with the echo's own level around it (two cycles
    // of 5 kHz each side), as the level may change with the echo time.
    float worst = 0;
    for (std::size_t i = 2; i < echo.size(); ++i) {
        float local = 0;
        for (std::size_t j = (i > 42 ? i - 40 : 0); j < std::min(echo.size(), i + 40); ++j) {
            local = std::max(local, std::abs(echo[j]));
        }
        if (local > 0.01f) {
            worst = std::max(worst, std::abs(echo[i] - echo[i - 2]) / (omega * local));
        }
    }
    EXPECT_LE(worst, 1.2f);
}

TEST(ColorFxTest, DubEchoStaysFiniteAtEveryRate) {
    expectFiniteAtEveryRate<ColorFxDubEchoEffect>();
}

TEST(ColorFxTest, SweepStaysFiniteAtEveryRate) {
    expectFiniteAtEveryRate<ColorFxSweepEffect>();
}

TEST(ColorFxTest, NoiseStaysFiniteAtEveryRate) {
    expectFiniteAtEveryRate<ColorFxNoise>();
}

TEST(ColorFxTest, FilterStaysFiniteAtEveryRate) {
    expectFiniteAtEveryRate<ColorFxFilter>();
}
// End of AI-generated text.

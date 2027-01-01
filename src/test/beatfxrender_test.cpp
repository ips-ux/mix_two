// AI-generated (Claude Code). Start of AI-generated text.
// The BEAT FX render harness. BeatFxRenderTest.RenderAll runs only when the
// environment variable MIXTWO_BEATFX_RENDER_DIR names a folder: it renders
// every Mix Two BEAT FX at BEAT 1/4, 1 and 4 beats (the REVERB and PITCH
// steps 2, 4 and 6) and LEVEL/DEPTH 0.5 and 1 to WAV files (24-bit) in that
// folder, and writes metrics.csv. The input is the WAV file that
// MIXTWO_BEATFX_RENDER_IN names, or a generated signal: a 120 BPM click, a
// 1 kHz sine at -20 dB and noise at -30 dB. The tempo is 120 BPM, or
// MIXTWO_BEATFX_RENDER_BPM, with a beat grid. Bar 1 is the original sound
// (effect OFF), bar 2 is ON, bar 3 is ON with silence in (the generated
// signal; a file plays on), bar 4 is OFF again. The denormal count is
// without the flush-to-zero mode that the engine sets on its audio thread,
// so it shows where an effect computes with denormals when that mode is off.
// BeatFxRenderTest.WavRoundTrip always runs: it checks the WAV code.
#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>
#include <cfloat>
#include <cmath>
#include <vector>

#include "effects/backends/builtin/beatfxdelayeffect.h"
#include "effects/backends/builtin/beatfxechoeffect.h"
#include "effects/backends/builtin/beatfxenigmajeteffect.h"
#include "effects/backends/builtin/beatfxfilterechoeffect.h"
#include "effects/backends/builtin/beatfxfiltereffect.h"
#include "effects/backends/builtin/beatfxflangereffect.h"
#include "effects/backends/builtin/beatfxmobiuseffect.h"
#include "effects/backends/builtin/beatfxmtdelayeffect.h"
#include "effects/backends/builtin/beatfxnoiseeffect.h"
#include "effects/backends/builtin/beatfxreverseeffect.h"
#include "effects/backends/builtin/beatfxrolleffect.h"
#include "effects/backends/builtin/beatfxroster.h"
#include "effects/backends/builtin/beatfxspiraleffect.h"
#include "effects/backends/builtin/beatfxstretcheffect.h"
#include "effects/backends/builtin/beatfxtranseffect.h"
#include "effects/backends/builtin/beatfxvinylbrakeeffect.h"
#ifdef __RUBBERBAND__
#include "effects/backends/builtin/beatfxpitcheffect.h"
#endif
#ifndef __MACAPPSTORE__
#include "effects/backends/builtin/beatfxreverbeffect.h"
#include "effects/backends/builtin/beatfxshimmerreverbeffect.h"
#endif
#include "test/beatfxtestrig.h"
#include "test/beatfxwav.h"

namespace {

using beatfxtest::Rig;

// The generated input: 4 bars, with bar 3 silent.
beatfxwav::Audio generatedInput(int sampleRate, double bpm) {
    beatfxwav::Audio audio;
    audio.sampleRate = sampleRate;
    const int beat = static_cast<int>(60.0 / bpm * sampleRate);
    const int frames = 16 * beat;
    audio.samples.assign(static_cast<std::size_t>(frames) * 2, 0.0f);
    uint32_t seed = 0x2468ace0u;
    const int clickFrames = sampleRate / 200;
    for (int f = 0; f < frames; ++f) {
        if (f >= 8 * beat && f < 12 * beat) {
            continue;
        }
        const int inBeat = f % beat;
        double v = 0.1 * std::sin(2 * M_PI * 1000.0 * f / sampleRate);
        if (inBeat < clickFrames) {
            v += 0.5 * (1.0 - static_cast<double>(inBeat) / clickFrames) *
                    std::sin(2 * M_PI * 3000.0 * f / sampleRate);
        }
        for (int c = 0; c < 2; ++c) {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            const double noise = (seed / 4294967295.0 * 2.0 - 1.0) * 0.0316;
            audio.samples[static_cast<std::size_t>(f) * 2 + c] = static_cast<float>(v + noise);
        }
    }
    return audio;
}

double db(double value) {
    return value > 0 ? 20 * std::log10(value) : -999.0;
}

// The three BEAT steps to render for `id`.
std::vector<int> renderSteps(const QString& id) {
    std::vector<int> steps;
    for (const char* label : {"1/4", "1", "4"}) {
        for (int i = 0; i < 32; ++i) {
            if (beatfx::stepLabel(id, i) == QLatin1String(label)) {
                steps.push_back(i);
                break;
            }
        }
    }
    if (steps.size() != 3) {
        steps = {2, 4, 6};
    }
    return steps;
}

template<class Effect>
void renderOne(const beatfxwav::Audio& input, double bpm, const QDir& dir, QTextStream* pCsv) {
    const QString id = Effect::getId().section(QChar('.'), -1);
    const int beat = static_cast<int>(60.0 / bpm * input.sampleRate);
    const int bar = 4 * beat;
    for (const int step : renderSteps(Effect::getId())) {
        for (const double depth : {0.5, 1.0}) {
            Rig<Effect> rig(step, depth, input.sampleRate);
            rig.setGrid(60.0 / bpm);
            const int n = rig.bufferFrames();
            beatfxwav::Audio output;
            output.sampleRate = input.sampleRate;
            output.samples.assign(input.samples.size(), 0.0f);
            std::vector<float> in(rig.samplesPerBuffer());
            const int onStart = bar;
            const int offStart = 3 * bar;
            bool on = false;
            for (int start = 0; start + n <= input.frames(); start += n) {
                std::copy(input.samples.begin() + start * 2,
                        input.samples.begin() + (start + n) * 2,
                        in.begin());
                const bool wantOn = start >= onStart && start < offStart;
                if (wantOn || on) {
                    const EffectEnableState state = !on
                            ? EffectEnableState::Enabling
                            : (wantOn ? EffectEnableState::Enabled
                                      : EffectEnableState::Disabling);
                    const auto& out = rig.run(in.data(), state);
                    std::copy(out.begin(), out.end(), output.samples.begin() + start * 2);
                    on = wantOn;
                } else {
                    std::copy(in.begin(), in.end(), output.samples.begin() + start * 2);
                }
            }
            // Metrics.
            double peak = 0, dry2 = 0, wet2 = 0, dc = 0, onStep = 0, offStep = 0, inStep = 0;
            int nan = 0, denormal = 0, onFrames = 0;
            for (int f = 1; f < output.frames(); ++f) {
                for (int c = 0; c < 2; ++c) {
                    const float v = output.samples[f * 2 + c];
                    const float x = input.samples[f * 2 + c];
                    if (!std::isfinite(v)) {
                        ++nan;
                        continue;
                    }
                    if (v != 0 && std::abs(v) < FLT_MIN) {
                        ++denormal;
                    }
                    peak = std::max(peak, static_cast<double>(std::abs(v)));
                    const double d = std::abs(v - output.samples[(f - 1) * 2 + c]);
                    inStep = std::max(inStep,
                            static_cast<double>(std::abs(x - input.samples[(f - 1) * 2 + c])));
                    if (std::abs(f - onStart) < n) {
                        onStep = std::max(onStep, d);
                    }
                    if (std::abs(f - offStart) < n) {
                        offStep = std::max(offStep, d);
                    }
                    if (f >= onStart && f < offStart) {
                        dry2 += static_cast<double>(x) * x;
                        wet2 += static_cast<double>(v) * v;
                        dc += v;
                        ++onFrames;
                    }
                }
            }
            // The tail: the last 10 ms block in bar 3 above -60 dBFS.
            double tailMs = 0;
            const int block = input.sampleRate / 100;
            for (int f = 2 * bar; f + block <= offStart; f += block) {
                double blockPeak = 0;
                for (int i = f * 2; i < (f + block) * 2; ++i) {
                    blockPeak = std::max(blockPeak, static_cast<double>(std::abs(output.samples[i])));
                }
                if (blockPeak > 0.001) {
                    tailMs = (f + block - 2 * bar) * 1000.0 / input.sampleRate;
                }
            }
            const QString name = QStringLiteral("%1_b%2_d%3.wav")
                                         .arg(id)
                                         .arg(step)
                                         .arg(depth, 0, 'f', 1);
            EXPECT_TRUE(beatfxwav::write(dir.filePath(name), output, beatfxwav::Format::Pcm24))
                    << name.toStdString();
            *pCsv << name << ',' << id << ',' << beatfx::stepLabel(Effect::getId(), step) << ','
                  << depth << ',' << db(peak) << ','
                  << db(std::sqrt(dry2 / std::max(1, onFrames))) << ','
                  << db(std::sqrt(wet2 / std::max(1, onFrames))) << ','
                  << dc / std::max(1, onFrames) << ',' << nan << ',' << denormal << ','
                  << onStep << ',' << offStep << ',' << inStep << ',' << tailMs << '\n';
            EXPECT_EQ(0, nan) << name.toStdString();
        }
    }
}

template<class... Effects>
void renderAll(const beatfxwav::Audio& input, double bpm, const QDir& dir, QTextStream* pCsv) {
    (renderOne<Effects>(input, bpm, dir, pCsv), ...);
}

TEST(BeatFxRenderTest, RenderAll) {
    const QString outDir = qEnvironmentVariable("MIXTWO_BEATFX_RENDER_DIR");
    if (outDir.isEmpty()) {
        GTEST_SKIP() << "set MIXTWO_BEATFX_RENDER_DIR to render";
    }
    const QDir dir(outDir);
    ASSERT_TRUE(dir.exists()) << outDir.toStdString();
    bool bpmOk = false;
    double bpm = qEnvironmentVariable("MIXTWO_BEATFX_RENDER_BPM").toDouble(&bpmOk);
    if (!bpmOk || bpm < 40 || bpm > 300) {
        bpm = 120.0;
    }
    beatfxwav::Audio input;
    const QString inPath = qEnvironmentVariable("MIXTWO_BEATFX_RENDER_IN");
    if (inPath.isEmpty()) {
        input = generatedInput(48000, bpm);
    } else {
        ASSERT_TRUE(beatfxwav::read(inPath, &input)) << inPath.toStdString();
    }
    ASSERT_TRUE(beatfxwav::write(dir.filePath(QStringLiteral("input.wav")),
            input,
            beatfxwav::Format::Pcm24));
    QFile csvFile(dir.filePath(QStringLiteral("metrics.csv")));
    ASSERT_TRUE(csvFile.open(QIODevice::WriteOnly | QIODevice::Text));
    QTextStream csv(&csvFile);
    csv << "file,effect,beat,depth,peak_db,rms_dry_db,rms_wet_db,dc,nan,denormal,"
           "on_step,off_step,input_step,tail_ms\n";
    renderAll<BeatFxLowCutEcho,
            BeatFxEcho,
            BeatFxMtDelayEffect,
            BeatFxSpiralEffect,
            BeatFxTransEffect,
            BeatFxEnigmaJetEffect,
            BeatFxFlanger,
            BeatFxPhaser,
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
            BeatFxStretchEffect>(input, bpm, dir, &csv);
#ifdef __RUBBERBAND__
    renderAll<BeatFxPitchEffect>(input, bpm, dir, &csv);
#endif
#ifndef __MACAPPSTORE__
    renderAll<BeatFxReverbEffect, BeatFxReverbUp, BeatFxReverbDown>(input, bpm, dir, &csv);
#endif
}

TEST(BeatFxRenderTest, WavRoundTrip) {
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    beatfxwav::Audio audio;
    audio.sampleRate = 44100;
    for (int f = 0; f < 1000; ++f) {
        const auto v = static_cast<float>(0.9 * std::sin(f * 0.05));
        audio.samples.push_back(v);
        audio.samples.push_back(-0.5f * v);
    }
    const struct {
        beatfxwav::Format format;
        double tolerance;
    } cases[] = {
            {beatfxwav::Format::Pcm16, 0.5 / 32768},
            {beatfxwav::Format::Pcm24, 0.5 / 8388608},
            {beatfxwav::Format::Float32, 0.0},
    };
    for (const auto& c : cases) {
        const QString path = temp.filePath(QStringLiteral("round.wav"));
        ASSERT_TRUE(beatfxwav::write(path, audio, c.format));
        beatfxwav::Audio back;
        ASSERT_TRUE(beatfxwav::read(path, &back));
        EXPECT_EQ(44100, back.sampleRate);
        ASSERT_EQ(audio.samples.size(), back.samples.size());
        double worst = 0;
        for (std::size_t i = 0; i < audio.samples.size(); ++i) {
            worst = std::max(worst, static_cast<double>(std::abs(audio.samples[i] - back.samples[i])));
        }
        EXPECT_LE(worst, c.tolerance + 1e-9);
    }
}

} // namespace
// End of AI-generated text.

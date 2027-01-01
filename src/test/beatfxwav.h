#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// A minimal WAV reader and writer for the BEAT FX render test: RIFF files
// with 16-bit or 24-bit PCM or 32-bit float samples. Test code only. The
// audio is held as interleaved stereo float; a mono file is read to both
// channels, a file with more channels gives its first two.

#include <QByteArray>
#include <QFile>
#include <QString>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace beatfxwav {

struct Audio {
    int sampleRate = 48000;
    // Interleaved left / right.
    std::vector<float> samples;
    int frames() const {
        return static_cast<int>(samples.size() / 2);
    }
};

enum class Format {
    Pcm16,
    Pcm24,
    Float32,
};

namespace detail {

inline void put16(QByteArray* pOut, uint16_t v) {
    pOut->append(static_cast<char>(v & 0xff));
    pOut->append(static_cast<char>((v >> 8) & 0xff));
}
inline void put32(QByteArray* pOut, uint32_t v) {
    put16(pOut, static_cast<uint16_t>(v & 0xffff));
    put16(pOut, static_cast<uint16_t>(v >> 16));
}
inline uint32_t get(const QByteArray& in, int at, int bytes) {
    uint32_t v = 0;
    for (int i = bytes - 1; i >= 0; --i) {
        v = (v << 8) | static_cast<uint8_t>(in[at + i]);
    }
    return v;
}

} // namespace detail

/// Writes `audio` (stereo) to `path`. Returns false if the file cannot be
/// written.
inline bool write(const QString& path, const Audio& audio, Format format) {
    const int bits = format == Format::Pcm16 ? 16 : (format == Format::Pcm24 ? 24 : 32);
    const int bytesPerSample = bits / 8;
    const uint32_t dataBytes = static_cast<uint32_t>(audio.samples.size() * bytesPerSample);
    QByteArray out;
    out.reserve(static_cast<int>(44 + dataBytes));
    out.append("RIFF");
    detail::put32(&out, 36 + dataBytes);
    out.append("WAVEfmt ");
    detail::put32(&out, 16);
    detail::put16(&out, format == Format::Float32 ? 3 : 1);
    detail::put16(&out, 2);
    detail::put32(&out, static_cast<uint32_t>(audio.sampleRate));
    detail::put32(&out, static_cast<uint32_t>(audio.sampleRate * 2 * bytesPerSample));
    detail::put16(&out, static_cast<uint16_t>(2 * bytesPerSample));
    detail::put16(&out, static_cast<uint16_t>(bits));
    out.append("data");
    detail::put32(&out, dataBytes);
    for (const float sample : audio.samples) {
        if (format == Format::Float32) {
            uint32_t v;
            std::memcpy(&v, &sample, 4);
            detail::put32(&out, v);
            continue;
        }
        const double limited = std::clamp(static_cast<double>(sample), -1.0, 1.0);
        // The same scale as read(): 2^15 or 2^23, with +1.0 at the top code.
        const double scale = format == Format::Pcm16 ? 32768.0 : 8388608.0;
        const auto v = static_cast<int32_t>(
                std::min(std::lround(limited * scale), static_cast<long>(scale) - 1));
        const auto u = static_cast<uint32_t>(v);
        out.append(static_cast<char>(u & 0xff));
        out.append(static_cast<char>((u >> 8) & 0xff));
        if (format == Format::Pcm24) {
            out.append(static_cast<char>((u >> 16) & 0xff));
        }
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    return file.write(out) == out.size();
}

/// Reads `path` into `pAudio`. Returns false for a file that is not a
/// 16 / 24-bit PCM or 32-bit float WAV file.
inline bool read(const QString& path, Audio* pAudio) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QByteArray in = file.readAll();
    if (in.size() < 12 || !in.startsWith("RIFF") || in.mid(8, 4) != "WAVE") {
        return false;
    }
    int channels = 0;
    int bits = 0;
    int formatTag = 0;
    int at = 12;
    while (at + 8 <= in.size()) {
        const QByteArray id = in.mid(at, 4);
        const int size = static_cast<int>(detail::get(in, at + 4, 4));
        const int body = at + 8;
        if (body + size > in.size()) {
            return false;
        }
        if (id == "fmt " && size >= 16) {
            formatTag = static_cast<int>(detail::get(in, body, 2));
            channels = static_cast<int>(detail::get(in, body + 2, 2));
            pAudio->sampleRate = static_cast<int>(detail::get(in, body + 4, 4));
            bits = static_cast<int>(detail::get(in, body + 14, 2));
            if (formatTag == 0xFFFE && size >= 26) {
                // WAVE_FORMAT_EXTENSIBLE: the sub-format starts with the tag.
                formatTag = static_cast<int>(detail::get(in, body + 24, 2));
            }
        } else if (id == "data") {
            const bool isFloat = formatTag == 3 && bits == 32;
            const bool isPcm = formatTag == 1 && (bits == 16 || bits == 24);
            if (channels < 1 || (!isFloat && !isPcm)) {
                return false;
            }
            const int bytes = bits / 8;
            const int frames = size / (bytes * channels);
            pAudio->samples.assign(static_cast<std::size_t>(frames) * 2, 0.0f);
            for (int f = 0; f < frames; ++f) {
                for (int c = 0; c < 2; ++c) {
                    const int channel = std::min(c, channels - 1);
                    const int pos = body + (f * channels + channel) * bytes;
                    float v;
                    if (isFloat) {
                        const uint32_t u = detail::get(in, pos, 4);
                        std::memcpy(&v, &u, 4);
                    } else if (bits == 16) {
                        v = static_cast<int16_t>(detail::get(in, pos, 2)) / 32768.0f;
                    } else {
                        uint32_t u = detail::get(in, pos, 3);
                        if (u & 0x800000u) {
                            u |= 0xff000000u;
                        }
                        v = static_cast<int32_t>(u) / 8388608.0f;
                    }
                    pAudio->samples[static_cast<std::size_t>(f) * 2 + c] = v;
                }
            }
            return true;
        }
        at = body + size + (size & 1);
    }
    return false;
}

} // namespace beatfxwav
// End of AI-generated text.

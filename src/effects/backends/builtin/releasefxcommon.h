#pragma once

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: shared pieces of the RELEASE FX (ECHO, VINYL BRAKE, BACKSPIN,
// rekordbox 6 manual p.163) that the per-deck hold-to-apply host plays.
// ECHO and BACKSPIN play what was heard before the push, so the host keeps
// a short recording of the deck's sound (History).

#include "util/samplebuffer.h"
#include "util/types.h"

namespace releasefx {

// Choice: every buffer is sized for this rate when the state is made (on
// the main thread) and never again, so the audio thread never allocates.
constexpr int kMaxSampleRate = 96000;
// Choice: the recording holds 2 seconds; BACKSPIN goes back at most this far
// (4 s at 48 kHz, as the buffer is sized for 96 kHz).
constexpr double kHistorySeconds = 2.0;
// Choice: the ECHO loop holds at most 2 seconds (4 beats at 120 BPM).
constexpr double kEchoSeconds = 2.0;
// Choice: VINYL BRAKE records at most 2 seconds.
constexpr double kBrakeSeconds = 2.0;

/// A stereo (interleaved) ring of the last frames of a deck's sound.
class History {
  public:
    explicit History(int frames)
            : m_buffer(frames * 2),
              m_frames(frames) {
        clear();
    }
    void clear() {
        m_buffer.clear();
        m_write = 0;
    }
    int frames() const {
        return m_frames;
    }
    std::size_t bytes() const {
        return static_cast<std::size_t>(m_buffer.size()) * sizeof(CSAMPLE);
    }
    void write(const CSAMPLE* pFrames, int count) {
        for (int f = 0; f < count; ++f) {
            m_buffer[m_write * 2] = pFrames[f * 2];
            m_buffer[m_write * 2 + 1] = pFrames[f * 2 + 1];
            m_write = m_write + 1 < m_frames ? m_write + 1 : 0;
        }
    }
    /// The sound `back` frames (fractional, 0 = the frame written last)
    /// before the last written frame, with linear interpolation.
    void read(double back, CSAMPLE* pLeft, CSAMPLE* pRight) const {
        if (back < 0) {
            back = 0;
        } else if (back > m_frames - 2) {
            back = m_frames - 2;
        }
        const int whole = static_cast<int>(back);
        const auto frac = static_cast<CSAMPLE>(back - whole);
        const int a = ((m_write - 1 - whole) % m_frames + m_frames) % m_frames;
        const int b = (a - 1 + m_frames) % m_frames;
        *pLeft = m_buffer[a * 2] * (1 - frac) + m_buffer[b * 2] * frac;
        *pRight = m_buffer[a * 2 + 1] * (1 - frac) + m_buffer[b * 2 + 1] * frac;
    }
    /// Copies the last `count` frames, oldest first, to `pDest`.
    void copyLast(CSAMPLE* pDest, int count) const {
        int index = ((m_write - count) % m_frames + m_frames) % m_frames;
        for (int f = 0; f < count; ++f) {
            pDest[f * 2] = m_buffer[index * 2];
            pDest[f * 2 + 1] = m_buffer[index * 2 + 1];
            index = index + 1 < m_frames ? index + 1 : 0;
        }
    }

  private:
    mixxx::SampleBuffer m_buffer;
    int m_frames;
    int m_write;
};

} // namespace releasefx
// End of AI-generated text.

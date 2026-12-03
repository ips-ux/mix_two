// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/anlzphrase.h"

#include <algorithm>
#include <cstdlib>
#include <limits>

namespace mixxx {
namespace rekordbox {

namespace {

// The layout of a PSSI section. All values are big-endian.
constexpr int kHeaderBytes = 0x20;     // the section header with the phrase header
constexpr int kEntryBytes = 24;        // one phrase
constexpr int kMaskStart = 0x12;       // the mask starts at the mood
constexpr int kLenEntryBytesAt = 0x0c; // u4, always 24
constexpr int kLenEntriesAt = 0x10;    // u2, the phrase count
constexpr int kMoodAt = 0x12;
constexpr int kEndBeatAt = 0x1a;
constexpr int kHeaderBytesAt = 0x1c; // two bytes of unknown meaning
constexpr int kBankAt = 0x1e;

constexpr quint8 kMaskBase[19] = {0xCB,
        0xE1,
        0xEE,
        0xFA,
        0xE5,
        0xEE,
        0xAD,
        0xEE,
        0xE9,
        0xD2,
        0xE9,
        0xEB,
        0xE1,
        0xE9,
        0xF3,
        0xE8,
        0xE9,
        0xF4,
        0xE1};

class Writer {
  public:
    Writer& u8(quint8 value) {
        m_bytes.append(static_cast<char>(value));
        return *this;
    }
    Writer& u16(quint16 value) {
        return u8(static_cast<quint8>(value >> 8)).u8(static_cast<quint8>(value & 0xff));
    }
    Writer& u32(quint32 value) {
        return u16(static_cast<quint16>(value >> 16)).u16(static_cast<quint16>(value & 0xffff));
    }
    Writer& zeros(int count) {
        m_bytes.append(QByteArray(count, '\0'));
        return *this;
    }
    QByteArray& bytes() {
        return m_bytes;
    }

  private:
    QByteArray m_bytes;
};

quint8 u8At(const QByteArray& bytes, int offset) {
    return static_cast<quint8>(bytes.at(offset));
}

quint16 u16At(const QByteArray& bytes, int offset) {
    return static_cast<quint16>((u8At(bytes, offset) << 8) | u8At(bytes, offset + 1));
}

quint32 u32At(const QByteArray& bytes, int offset) {
    return (static_cast<quint32>(u16At(bytes, offset)) << 16) | u16At(bytes, offset + 2);
}

/// XORs the bytes from the mood to the end with the mask (both ways).
void applyMask(QByteArray* pSection, int phraseCount) {
    const QByteArray mask = anlz::phraseMask(phraseCount);
    for (int i = kMaskStart; i < pSection->size(); ++i) {
        (*pSection)[i] = static_cast<char>(
                u8At(*pSection, i) ^ u8At(mask, (i - kMaskStart) % mask.size()));
    }
}

/// One reading of unmasked section bytes whose size is already checked.
/// Returns nullopt when the reading is not plausible.
std::optional<AnlzPhrases> readPlain(const QByteArray& bytes, int phraseCount) {
    AnlzPhrases result;
    result.mood = u16At(bytes, kMoodAt);
    if (result.mood < 1 || result.mood > 3) {
        return std::nullopt;
    }
    result.endBeat = u16At(bytes, kEndBeatAt);
    result.headerBytes = {u8At(bytes, kHeaderBytesAt), u8At(bytes, kHeaderBytesAt + 1)};
    result.bank = u8At(bytes, kBankAt);
    result.phrases.reserve(phraseCount);
    for (int i = 0; i < phraseCount; ++i) {
        const int at = kHeaderBytes + kEntryBytes * i;
        if (u16At(bytes, at) != i + 1) {
            return std::nullopt;
        }
        AnlzPhrase phrase;
        phrase.beat = u16At(bytes, at + 2);
        phrase.kind = u16At(bytes, at + 4);
        phrase.k1 = u8At(bytes, at + 7);
        phrase.k2 = u8At(bytes, at + 9);
        phrase.b = u8At(bytes, at + 11);
        phrase.beat2 = u16At(bytes, at + 12);
        phrase.beat3 = u16At(bytes, at + 14);
        phrase.beat4 = u16At(bytes, at + 16);
        phrase.k3 = u8At(bytes, at + 19);
        phrase.fill = u8At(bytes, at + 21);
        phrase.fillBeat = u16At(bytes, at + 22);
        result.phrases.append(phrase);
    }
    return result;
}

} // namespace

namespace anlz {

QByteArray phraseMask(int phraseCount) {
    QByteArray mask;
    mask.reserve(static_cast<int>(sizeof(kMaskBase)));
    for (const quint8 base : kMaskBase) {
        mask.append(static_cast<char>((base + phraseCount) & 0xff));
    }
    return mask;
}

QByteArray phraseSection(const AnlzPhrases& phrases, bool masked) {
    const int count = static_cast<int>(phrases.phrases.size());
    Writer writer;
    writer.bytes().append("PSSI", 4);
    writer.u32(kHeaderBytes)
            .u32(static_cast<quint32>(kHeaderBytes + kEntryBytes * count))
            .u32(kEntryBytes)
            .u16(static_cast<quint16>(count))
            .u16(phrases.mood)
            .zeros(6)
            .u16(phrases.endBeat)
            .u8(phrases.headerBytes[0])
            .u8(phrases.headerBytes[1])
            .u8(phrases.bank)
            .u8(0);
    for (int i = 0; i < count; ++i) {
        const AnlzPhrase& phrase = phrases.phrases[i];
        writer.u16(static_cast<quint16>(i + 1))
                .u16(phrase.beat)
                .u16(phrase.kind)
                .u8(0)
                .u8(phrase.k1)
                .u8(0)
                .u8(phrase.k2)
                .u8(0)
                .u8(phrase.b)
                .u16(phrase.beat2)
                .u16(phrase.beat3)
                .u16(phrase.beat4)
                .u8(0)
                .u8(phrase.k3)
                .u8(0)
                .u8(phrase.fill)
                .u16(phrase.fillBeat);
    }
    if (masked) {
        applyMask(&writer.bytes(), count);
    }
    return writer.bytes();
}

std::optional<AnlzPhrases> phrasesFromSection(
        const QByteArray& section, bool* pMasked) {
    if (section.size() < kHeaderBytes || !section.startsWith("PSSI") ||
            u32At(section, 4) != static_cast<quint32>(kHeaderBytes) ||
            u32At(section, 8) != static_cast<quint32>(section.size()) ||
            u32At(section, kLenEntryBytesAt) != static_cast<quint32>(kEntryBytes)) {
        return std::nullopt;
    }
    const int count = u16At(section, kLenEntriesAt);
    if (section.size() != kHeaderBytes + kEntryBytes * count) {
        return std::nullopt;
    }
    // Both readings are tried. In practice at most one is plausible: the
    // mask changes the mood bytes so that only one reading gives a mood of
    // 1-3. If both were plausible, the unmasked reading wins, as the parser
    // decides (masked only when the raw mood is above 20).
    std::optional<AnlzPhrases> result = readPlain(section, count);
    bool masked = false;
    if (!result) {
        QByteArray unmasked = section;
        applyMask(&unmasked, count);
        result = readPlain(unmasked, count);
        masked = result.has_value();
    }
    if (result && pMasked) {
        *pMasked = masked;
    }
    return result;
}

} // namespace anlz

// AI-generated (Claude Code). Start of AI-generated text.
namespace {

// Two beat times within this many ms are the same beat (the grids round
// each beat to whole ms). A moved grid may have every beat this far from the
// common move.
constexpr qint64 kSameBeatMs = 1;

/// The index of the item of `grid` nearest to `ms` (the grid is sorted), or
/// -1 for an empty grid.
int indexOfNearestBeat(const QVector<quint32>& grid, quint32 ms) {
    int best = -1;
    qint64 bestDistance = std::numeric_limits<qint64>::max();
    for (int i = 0; i < grid.size(); ++i) {
        const qint64 distance = std::abs(static_cast<qint64>(grid.at(i)) - static_cast<qint64>(ms));
        if (distance >= bestDistance) {
            break;
        }
        best = i;
        bestDistance = distance;
    }
    return best;
}

/// The length of a beat in ms from the first two beats of the grid, or 0.
qint64 beatLengthMs(const QVector<quint32>& grid) {
    if (grid.size() < 2) {
        return 0;
    }
    return static_cast<qint64>(grid.at(1)) - static_cast<qint64>(grid.at(0));
}

/// The beat number moved by `shift`. Beat number 0 means "no beat" and stays
/// 0. False when the result is not a beat number.
bool shiftBeat(quint16* pBeat, int shift, bool zeroIsNoBeat) {
    if (zeroIsNoBeat && *pBeat == 0) {
        return true;
    }
    const int moved = static_cast<int>(*pBeat) + shift;
    if (moved < 1 || moved > std::numeric_limits<quint16>::max()) {
        return false;
    }
    *pBeat = static_cast<quint16>(moved);
    return true;
}

} // namespace

std::optional<AnlzPhrases> anlz::phrasesForGrid(
        const AnlzStickPhrases& stickPhrases, const QVector<quint32>& gridMs) {
    const QVector<quint32>& stickGrid = stickPhrases.gridMs;
    if (stickGrid.isEmpty() || gridMs.isEmpty()) {
        return std::nullopt;
    }
    // A grid that moved by less than a quarter of a beat (the same tempo,
    // nudged by hand or analysed again) keeps its phrases.
    qint64 beatMs = beatLengthMs(stickGrid);
    if (beatMs <= 0) {
        beatMs = beatLengthMs(gridMs);
    }
    const auto isNearMove = [beatMs](qint64 moveMs) {
        return std::abs(moveMs) <= kSameBeatMs || 4 * std::abs(moveMs) < beatMs;
    };
    // The shift: export beat i + shift is stick beat i. Either the first
    // stick beat is near a beat of the export grid, or the first export beat
    // is near a beat of the stick grid. moveMs: export time minus stick time.
    int shift = 0;
    qint64 moveMs = 0;
    const int index = indexOfNearestBeat(gridMs, stickGrid.first());
    const qint64 indexMoveMs =
            static_cast<qint64>(gridMs.at(index)) - static_cast<qint64>(stickGrid.first());
    if (isNearMove(indexMoveMs)) {
        shift = index;
        moveMs = indexMoveMs;
    } else {
        const int stickIndex = indexOfNearestBeat(stickGrid, gridMs.first());
        const qint64 stickMoveMs = static_cast<qint64>(gridMs.first()) -
                static_cast<qint64>(stickGrid.at(stickIndex));
        if (!isNearMove(stickMoveMs)) {
            return std::nullopt;
        }
        shift = -stickIndex;
        moveMs = stickMoveMs;
    }
    // Every stick beat up to the end beat of the phrases must be in the
    // export grid at the same shift, each within 1 ms of the same move. A
    // stick beat before the export grid has no phrase on it (the shift
    // checks below refuse a beat number below 1).
    const int lastBeat = std::min<int>(stickPhrases.phrases.endBeat, stickGrid.size());
    for (int beat = 1; beat <= lastBeat; ++beat) {
        const int exportBeat = beat + shift;
        if (exportBeat < 1) {
            continue;
        }
        if (exportBeat > gridMs.size()) {
            return std::nullopt;
        }
        const qint64 beatMoveMs = static_cast<qint64>(gridMs.at(exportBeat - 1)) -
                static_cast<qint64>(stickGrid.at(beat - 1));
        if (std::abs(beatMoveMs - moveMs) > kSameBeatMs) {
            return std::nullopt;
        }
    }
    AnlzPhrases result = stickPhrases.phrases;
    if (shift == 0) {
        return result;
    }
    if (!shiftBeat(&result.endBeat, shift, false)) {
        return std::nullopt;
    }
    for (AnlzPhrase& phrase : result.phrases) {
        if (!shiftBeat(&phrase.beat, shift, false) ||
                !shiftBeat(&phrase.beat2, shift, true) ||
                !shiftBeat(&phrase.beat3, shift, true) ||
                !shiftBeat(&phrase.beat4, shift, true) ||
                !shiftBeat(&phrase.fillBeat, shift, true)) {
            return std::nullopt;
        }
    }
    return result;
}
// End of AI-generated text.

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
